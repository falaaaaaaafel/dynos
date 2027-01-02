//! LocalSend for dynOS: files to and from the phones and computers on the same network, which have the LocalSend app.

mod call;
mod cert;
mod control;
mod find;
mod net;
mod person;
mod save;
mod send;
mod serve;
#[cfg(test)]
mod testing;
#[cfg(test)]
mod tests;
mod wire;

use crate::cert::Identity;
use crate::serve::{Limits, Server};
use crate::wire::{Info, PORT, VERSION};
use landlock::{ABI, Access, AccessFs, CompatLevel, Compatible, Ruleset, RulesetAttr, RulesetCreatedAttr, path_beneath_rules};
use serde_json::json;
use std::io::Write;
use std::net::Ipv4Addr;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode, Stdio};
use std::sync::Arc;
use std::time::Duration;
use tokio::io::AsyncReadExt;
use tokio::signal::unix::{SignalKind, signal};
use tokio::sync::{mpsc, watch};

const USAGE: &str = "usage: dynos-localsend on | off | status      whether others see this computer and may ask; status is JSON
       dynos-localsend browse                 who is there, a line of JSON whenever that changes, until its input ends
       dynos-localsend send ID NAME FILE...   a line of JSON for every step; ID is one that browse gave
       dynos-localsend serve                  runs while it is on (dynos-localsend.service)";
const UNIT: &str = "dynos-localsend.service";
/// The service does not start again after this: another program has the port.
const TAKEN: u8 = 69;

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| "/nowhere".into())
}

fn from(variable: &str, otherwise: impl FnOnce() -> PathBuf) -> PathBuf {
    std::env::var_os(variable).map(PathBuf::from).filter(|path| path.is_absolute()).unwrap_or_else(otherwise)
}

/// Its certificate, and whether it is off
fn state() -> PathBuf {
    from("XDG_STATE_HOME", || home().join(".local/state")).join("dynos-localsend")
}

fn socket() -> PathBuf {
    from("XDG_RUNTIME_DIR", || "/nowhere".into()).join("dynos-localsend/control")
}

/// The folder that the person has chosen for downloads
fn downloads() -> PathBuf {
    let config = from("XDG_CONFIG_HOME", || home().join(".config")).join("user-dirs.dirs");
    let text = std::fs::read_to_string(config).unwrap_or_default();
    let said = text.lines().find_map(|line| line.trim().strip_prefix("XDG_DOWNLOAD_DIR=")).map(|path| path.trim_matches('"'));
    let path = said.map(|path| path.strip_prefix("$HOME").map_or_else(|| PathBuf::from(path), |rest| home().join(rest.trim_start_matches('/'))));
    path.filter(|path| path.is_absolute() && *path != home() && *path != Path::new("/")).unwrap_or_else(|| home().join("Downloads"))
}

/// The name that this computer has for people
fn name() -> String {
    let about = std::fs::read_to_string("/etc/machine-info").unwrap_or_default();
    let pretty = about.lines().find_map(|line| line.strip_prefix("PRETTY_HOSTNAME=")).map(|name| wire::plain(name.trim_matches('"'), 40));
    let plain = || std::fs::read_to_string("/proc/sys/kernel/hostname").map(|name| wire::plain(&name, 40)).ok();
    pretty.filter(|name| !name.is_empty()).or_else(plain).filter(|name| !name.is_empty()).unwrap_or_else(|| "dynOS".into())
}

fn about() -> Info {
    Info { alias: name(), version: VERSION.into(), device_model: Some("dynOS".into()), device_type: Some("desktop".into()), ..Info::default() }
}

fn port() -> u16 {
    std::env::var("DYNOS_LOCALSEND_PORT").ok().and_then(|port| port.parse().ok()).unwrap_or(PORT)
}

fn say(what: serde_json::Value) {
    let mut out = std::io::stdout().lock();
    // Nobody listens any more: nothing that is done here is of use to somebody then.
    if writeln!(out, "{what}").and_then(|()| out.flush()).is_err() {
        std::process::exit(1);
    }
}

/// From here on this program sees and writes what it needs and nothing else of this person: no keys, no documents, no settings.
fn shut_in(writes: &[&Path]) -> Result<(), landlock::RulesetError> {
    let all = AccessFs::from_all(ABI::V5);
    Ruleset::default()
        .set_compatibility(CompatLevel::BestEffort)
        .handle_access(all)?
        .create()?
        .add_rules(path_beneath_rules(["/usr", "/etc", "/proc", "/dev/null", "/dev/urandom"], AccessFs::from_read(ABI::V5)))?
        .add_rules(path_beneath_rules(writes, all & !AccessFs::Execute & !AccessFs::MakeChar & !AccessFs::MakeBlock & !AccessFs::IoctlDev))?
        .restrict_self()
        .map(|_| ())
}

fn serve() -> Result<(), (u8, String)> {
    let fail = |what: &str| { let what = what.to_string(); move |error: std::io::Error| (1, format!("{what}: {error}")) };
    let (state, downloads, control) = (state(), downloads(), socket());
    let runtime = control.parent().unwrap_or(Path::new("/nowhere"));
    for folder in [&state, &downloads, runtime] {
        std::fs::create_dir_all(folder).map_err(fail("a folder cannot be made"))?;
    }
    // Before there is a second thread: it holds for all that come after.
    shut_in(&[&state, &downloads, runtime]).map_err(|error| (1, format!("it cannot be shut in: {error}")))?;
    let identity = Arc::new(Identity::kept(&state).map_err(fail("the certificate cannot be kept"))?);
    save::sweep(&downloads);
    threads(2).block_on(async move {
        let listener = tokio::net::TcpListener::bind((Ipv4Addr::UNSPECIFIED, port())).await.map_err(|error| (if error.kind() == std::io::ErrorKind::AddrInUse { TAKEN } else { 1 }, format!("the port of LocalSend cannot be used: {error}")))?;
        let (server, events) = Server::new(identity, about, downloads, Limits::default());
        let mut over = signal(SignalKind::terminate()).map_err(fail("no signals"))?;
        println!("ready");
        tokio::select! {
            () = server.clone().run(listener) => Ok(()),
            result = find::run(server.clone(), port()) => result.map_err(fail("nobody can be looked for")),
            result = control::run(server.clone(), &control) => result.map_err(fail("the panel cannot ask")),
            result = person::attend(server.clone(), events) => result.map_err(|error| (1, format!("the message bus: {error}"))),
            _ = over.recv() => Ok(()),
        }
    })
}

fn threads(count: usize) -> tokio::runtime::Runtime {
    tokio::runtime::Builder::new_multi_thread().worker_threads(count).max_blocking_threads(24).thread_keep_alive(Duration::from_secs(3)).enable_all().build().expect("threads can be started")
}

fn systemctl(words: &[&str]) -> bool {
    Command::new("systemctl").arg("--user").args(words).stdin(Stdio::null()).stdout(Stdio::null()).status().is_ok_and(|status| status.success())
}

fn off() -> PathBuf {
    state().join("off")
}

fn switch(on: bool) -> bool {
    if on {
        let _ = std::fs::remove_file(off());
        systemctl(&["reset-failed", UNIT]);
        systemctl(&["start", UNIT])
    } else {
        std::fs::create_dir_all(state()).and_then(|()| std::fs::write(off(), "")).is_ok() & systemctl(&["stop", UNIT])
    }
}

/// Why nobody can be looked for now
fn silent() -> &'static str {
    if off().exists() {
        "LocalSend is off."
    } else if std::net::TcpListener::bind((Ipv4Addr::UNSPECIFIED, port())).is_err_and(|error| error.kind() == std::io::ErrorKind::AddrInUse) {
        "Another program uses the port of LocalSend. Close the LocalSend app on this computer, then turn LocalSend on here."
    } else {
        "LocalSend does not run. Turn it on."
    }
}

/// Ends when the one who started this goes away, or says so.
async fn until_told() {
    let mut buffer = [0u8; 64];
    let mut input = tokio::io::stdin();
    while !matches!(input.read(&mut buffer).await, Ok(0) | Err(_)) {}
}

async fn browse() -> bool {
    let Ok((mut lines, _hold)) = control::listen(&socket(), &control::Wish::Browse).await else {
        say(json!({ "error": silent() }));
        return false;
    };
    tokio::spawn(async {
        until_told().await;
        std::process::exit(0);
    });
    while let Ok(Some(line)) = lines.next_line().await {
        if let Ok(news) = serde_json::from_str(&line) {
            say(news);
        }
    }
    say(json!({ "error": silent() }));
    false
}

async fn deliver(id: &str, who: &str, paths: Vec<PathBuf>) -> bool {
    let Some(place) = find::place(id) else {
        say(json!({ "error": "This device cannot be found any more." }));
        return false;
    };
    let who = Some(wire::plain(who, 40)).filter(|who| !who.is_empty()).unwrap_or_else(|| "The device".into());
    let (halt, halted) = watch::channel(false);
    tokio::spawn(async move {
        if let (Ok(mut over), Ok(mut cut)) = (signal(SignalKind::terminate()), signal(SignalKind::interrupt())) {
            tokio::select! { _ = over.recv() => {} _ = cut.recv() => {} }
            halt.send_replace(true);
        }
        std::future::pending::<()>().await;
    });
    // The one who gets the files can stop it by a call to the service. Without the service it is noticed a little later.
    let (stop, stops) = mpsc::unbounded_channel();
    tokio::spawn(async move {
        if let Ok((mut lines, _hold)) = control::listen(&socket(), &control::Wish::Stops).await {
            while let Ok(Some(line)) = lines.next_line().await {
                if let Ok(control::Heard::Stopped(ip, session)) = serde_json::from_str(&line)
                    && stop.send((ip, session)).is_err()
                {
                    return;
                }
            }
        }
        std::future::pending::<()>().await;
    });
    let work = async {
        let identity = Identity::kept(&state()).map_err(|error| send::Why::Other(format!("The certificate of this computer cannot be read: {error}.")))?;
        let items = tokio::task::spawn_blocking(move || send::items(&paths)).await.unwrap_or_else(|_| Err(send::Why::Other("The files cannot be read.".into())))?;
        let me = Info { port: Some(port()), protocol: Some("https".into()), fingerprint: identity.fingerprint.clone(), ..about() };
        let step = |step| match step {
            send::Step::Waits => say(json!({ "waiting": true })),
            send::Step::Goes { sent, size } => say(json!({ "accepted": true, "sent": sent, "total": size })),
        };
        send::send(&identity, &me, &place, &who, &items, step, halted, stops).await
    };
    let (good, words) = match work.await {
        Ok(()) => (true, json!({ "done": true })),
        Err(send::Why::Declined) => (false, json!({ "error": format!("{who} declined."), "why": "declined" })),
        Err(send::Why::Stopped) => (false, json!({ "error": format!("{who} stopped it."), "why": "stopped" })),
        Err(send::Why::Other(words)) => (false, json!({ "error": words })),
    };
    say(words);
    good
}

fn main() -> ExitCode {
    let words: Vec<String> = std::env::args_os().skip(1).map(|word| word.to_string_lossy().into_owned()).collect();
    let good = match words.iter().map(String::as_str).collect::<Vec<_>>()[..] {
        ["serve"] => match serve() {
            Ok(()) => true,
            Err((code, words)) => {
                eprintln!("{words}");
                return ExitCode::from(code);
            }
        },
        ["on"] => switch(true),
        ["off"] => switch(false),
        ["status"] => {
            let on = systemctl(&["is-active", "--quiet", UNIT]);
            say(json!({ "state": if on { "on" } else { "off" }, "why": if on { "" } else { silent() } }));
            true
        }
        ["browse"] => threads(1).block_on(browse()),
        ["send", id, who, _, ..] => {
            let paths = std::env::args_os().skip(4).map(PathBuf::from).collect();
            let runtime = threads(2);
            let good = runtime.block_on(deliver(id, who, paths));
            runtime.shutdown_background();
            good
        }
        _ => {
            eprintln!("{USAGE}");
            return ExitCode::from(2);
        }
    };
    if good { ExitCode::SUCCESS } else { ExitCode::FAILURE }
}
