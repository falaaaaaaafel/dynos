//! The person at the screen: is asked before anything comes in, sees how far it is, and hears how it ended. All of it as notifications.

use crate::serve::{Answer, Event, How, Server};
use crate::wire::{size, things};
use std::collections::{HashMap, VecDeque};
use std::path::PathBuf;
use std::sync::Arc;
use std::time::{Duration, Instant};
use tokio::sync::{mpsc, oneshot};
use zbus::export::ordered_stream::OrderedStreamExt;
use zbus::zvariant::{OwnedObjectPath, Value};

const APP: &str = "LocalSend";

#[zbus::proxy(interface = "org.freedesktop.Notifications", default_service = "org.freedesktop.Notifications", default_path = "/org/freedesktop/Notifications", gen_blocking = false)]
trait Notes {
    #[allow(clippy::too_many_arguments)]
    fn notify(&self, app: &str, replaces: u32, icon: &str, title: &str, text: &str, actions: &[&str], hints: HashMap<&str, Value<'_>>, time: i32) -> zbus::Result<u32>;
    fn close_notification(&self, number: u32) -> zbus::Result<()>;
    #[zbus(signal)]
    fn action_invoked(&self, number: u32, action: &str) -> zbus::Result<()>;
    #[zbus(signal)]
    fn notification_closed(&self, number: u32, reason: u32) -> zbus::Result<()>;
}

#[zbus::proxy(interface = "org.freedesktop.login1.Session", default_service = "org.freedesktop.login1", default_path = "/org/freedesktop/login1/session/auto", gen_blocking = false)]
trait Session {
    #[zbus(property(emits_changed_signal = "false"))]
    fn locked_hint(&self) -> zbus::Result<bool>;
}

#[zbus::proxy(interface = "org.freedesktop.FileManager1", default_service = "org.freedesktop.FileManager1", default_path = "/org/freedesktop/FileManager1", gen_blocking = false)]
trait Files {
    fn show_items(&self, uris: &[String], startup: &str) -> zbus::Result<()>;
}

type Command<'a> = (&'a str, Vec<&'a str>, bool);

#[zbus::proxy(interface = "org.freedesktop.systemd1.Manager", default_service = "org.freedesktop.systemd1", default_path = "/org/freedesktop/systemd1", gen_blocking = false)]
trait Starter {
    fn start_transient_unit(&self, name: &str, mode: &str, about: &[(&str, Value<'_>)], more: &[(&str, Vec<(&str, Value<'_>)>)]) -> zbus::Result<OwnedObjectPath>;
}

struct Note<'a> {
    title: String,
    text: String,
    actions: &'a [&'a str],
    /// Waits for an answer; does not go by itself
    asks: bool,
    part: Option<i32>,
}

struct Person {
    notes: NotesProxy<'static>,
    session: Option<SessionProxy<'static>>,
    files: FilesProxy<'static>,
    starter: StarterProxy<'static>,
    asked: Option<(u32, u64, oneshot::Sender<Answer>)>,
    coming: Option<Coming>,
    shown: VecDeque<(u32, Vec<PathBuf>)>,
}

/// What comes in now
struct Coming {
    number: u32,
    key: u64,
    since: Instant,
    /// How much of it the person was told, in percent
    told: i32,
    /// The person has put it away: it comes back only when everything is there.
    away: bool,
}

/// The text of a notification can have marks in it; names from others must not.
fn bare(text: &str) -> String {
    text.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;")
}

/// How it ended, in words: title and text. None: the person knows, or nothing is worth saying.
fn ending(who: &str, what: &str, made: &[PathBuf], missing: usize, how: How) -> Option<(String, String)> {
    let names: Vec<String> = made.iter().filter_map(|at| Some(at.file_name()?.to_string_lossy().into_owned())).collect();
    let there = format!("{} in Downloads", things(names.iter().map(String::as_str)));
    Some(match (how, made.is_empty(), missing) {
        (How::WeStopped, ..) => return None,
        (How::TheyStopped, ..) => (format!("{who} stopped sharing"), format!("{what} did not arrive.")),
        (How::DiskFull, true, _) => ("The disk is full".into(), format!("{what} from {who} could not be saved.")),
        (How::DiskFull, false, n) => ("The disk is full".into(), format!("{there}. {n} {} from {who} could not be saved.", if n == 1 { "file" } else { "files" })),
        (_, false, 0) => (format!("From {who}"), there),
        (How::Lost, true, _) => (format!("Nothing arrived from {who}"), "The connection broke. Ask for it once more, and keep both on the same Wi-Fi.".into()),
        (How::Lost, false, n) => (format!("Not everything arrived from {who}"), format!("{there}. {n} {} missing: the connection broke.", if n == 1 { "file is" } else { "files are" })),
        (How::Through, true, _) => (format!("Nothing arrived from {who}"), format!("{what} did not come whole. Ask for it once more.")),
        (How::Through, false, n) => (format!("Not everything arrived from {who}"), format!("{there}. {n} {} not come whole.", if n == 1 { "file did" } else { "files did" })),
    })
}

impl Person {
    async fn show(&self, replaces: u32, note: Note<'_>) -> u32 {
        let mut hints = HashMap::from([("urgency", Value::U8(if note.asks { 2 } else { 1 })), ("category", Value::from("transfer"))]);
        if let Some(part) = note.part {
            hints.insert("value", Value::I32(part));
        }
        let stays = note.asks || note.part.is_some();
        self.notes.notify(APP, replaces, "dynos-share", &note.title, &bare(&note.text), note.actions, hints, if stays { 0 } else { -1 }).await.unwrap_or_else(|error| {
            eprintln!("no notification: {error}");
            0
        })
    }

    async fn say(&self, title: String, text: String) {
        self.show(0, Note { title, text, actions: &[], asks: false, part: None }).await;
    }

    async fn heard(&mut self, event: Event) {
        match event {
            Event::Ask { key, who, what, size: much, reply } => {
                // When it cannot be known, the answer is the safe one.
                let locked = match &self.session {
                    Some(session) => session.locked_hint().await.unwrap_or(true),
                    None => true,
                };
                if locked {
                    let _ = reply.send(Answer::Locked);
                    return self.say("Sharing was declined".into(), "A device wanted to share something while the screen was locked. It can try again now.".into()).await;
                }
                let note = Note { title: format!("{who} would like to share"), text: format!("{what}, {}", size(much)), actions: &["accept", "Accept", "decline", "Decline"], asks: true, part: None };
                match self.show(0, note).await {
                    0 => drop(reply.send(Answer::No)),
                    number => self.asked = Some((number, key, reply)),
                }
            }
            Event::Withdrawn { key, who, what } => {
                if let Some((number, ..)) = self.asked.take_if(|(_, asked, _)| *asked == key) {
                    let _ = self.notes.close_notification(number).await;
                    self.say(format!("{who} no longer waits"), format!("{what} did not come in.")).await;
                }
            }
            Event::NoRoom { who, what, size: much } => self.say(format!("{who} would like to share"), format!("{what} needs {}. There is not enough room on the disk.", size(much))).await,
            Event::Coming { key, who, what, got, size: all } => {
                let mut now = self.coming.take_if(|coming| coming.key == key).unwrap_or(Coming { number: 0, key, since: Instant::now(), told: -1, away: false });
                let part = (got.saturating_mul(100) / all.max(1)).min(100) as i32;
                // What is there within a second needs no picture of how far it is.
                if !now.away && now.since.elapsed() > Duration::from_millis(900) && part != now.told {
                    let note = Note { title: format!("From {who}"), text: format!("{what}: {} of {}", size(got), size(all)), actions: &["stop", "Cancel"], asks: false, part: Some(part) };
                    (now.number, now.told) = (self.show(now.number, note).await, part);
                }
                self.coming = Some(now);
            }
            Event::Ended { key, who, what, made, missing, how } => {
                let number = self.coming.take_if(|coming| coming.key == key).map_or(0, |coming| if coming.away { 0 } else { coming.number });
                let Some((title, text)) = ending(&who, &what, &made, missing, how) else {
                    let _ = self.notes.close_notification(number).await;
                    return;
                };
                let actions: &[&str] = match made.len() {
                    0 => &[],
                    1 => &["open", "Open", "show", "Show in Vault"],
                    _ => &["show", "Show in Vault"],
                };
                println!("{} of one sharing came whole", if missing == 0 { "all" } else { "not all" });
                let number = self.show(number, Note { title, text, actions, asks: false, part: None }).await;
                if number != 0 && !made.is_empty() {
                    self.shown.push_back((number, made));
                    self.shown.truncate(20);
                }
            }
        }
    }

    async fn pressed(&mut self, server: &Server, number: u32, action: Option<&str>) {
        if let Some((_, _, reply)) = self.asked.take_if(|(asked, ..)| *asked == number) {
            let yes = matches!(action, Some("accept" | "default"));
            let _ = reply.send(if yes { Answer::Yes } else { Answer::No });
            if action.is_some() {
                let _ = self.notes.close_notification(number).await;
            }
        } else if let Some(coming) = self.coming.as_mut().filter(|coming| coming.number == number) {
            // Put away is not stopped: only the button is.
            match action {
                Some("stop") => server.stop(coming.key),
                Some(_) => {}
                None => coming.away = true,
            }
        } else if let Some(at) = self.shown.iter().position(|(shown, _)| *shown == number)
            && let Some((_, made)) = self.shown.remove(at)
            && let Some(action) = action
        {
            self.open(&made, action).await;
        }
    }

    /// Not from in here: this program may see nothing but Downloads, and what it starts could not either.
    async fn open(&self, made: &[PathBuf], action: &str) {
        let result = if action == "open" {
            let path = made[0].to_string_lossy();
            let command: Vec<Command<'_>> = vec![("/usr/bin/xdg-open", vec!["xdg-open", &path], false)];
            let about = [("ExecStart", Value::from(command)), ("CollectMode", Value::from("inactive-or-failed")), ("ExitType", Value::from("cgroup"))];
            self.starter.start_transient_unit(&format!("app-localsend-{}.service", crate::wire::secret()), "fail", &about, &[]).await.map(|_| ())
        } else {
            let uris: Vec<String> = made.iter().map(|at| uri(at)).collect();
            self.files.show_items(&uris, "").await
        };
        if let Err(error) = result {
            eprintln!("it could not be shown: {error}");
        }
    }
}

fn uri(path: &std::path::Path) -> String {
    use std::os::unix::ffi::OsStrExt;
    let way: String = path.as_os_str().as_bytes().iter().map(|b| if b.is_ascii_alphanumeric() || b"/-_.~".contains(b) { char::from(*b).to_string() } else { format!("%{b:02X}") }).collect();
    format!("file://{way}")
}

/// Until the server ends, or the message bus does.
pub async fn attend(server: Arc<Server>, mut events: mpsc::UnboundedReceiver<Event>) -> zbus::Result<()> {
    let bus = zbus::Connection::session().await?;
    let notes = NotesProxy::new(&bus).await?;
    let session = match zbus::Connection::system().await {
        Ok(system) => SessionProxy::new(&system).await.ok(),
        Err(_) => None,
    };
    let (mut actions, mut closed) = (notes.receive_action_invoked().await?, notes.receive_notification_closed().await?);
    let mut person = Person { files: FilesProxy::new(&bus).await?, starter: StarterProxy::new(&bus).await?, notes, session, asked: None, coming: None, shown: VecDeque::new() };
    loop {
        tokio::select! {
            event = events.recv() => match event {
                Some(event) => person.heard(event).await,
                None => return Ok(()),
            },
            action = actions.next() => {
                let Some(action) = action else { return Err(zbus::Error::InputOutput(Arc::new(std::io::ErrorKind::ConnectionAborted.into()))) };
                if let Ok(said) = action.args() { person.pressed(&server, said.number, Some(said.action)).await }
            }
            gone = closed.next() => {
                let Some(gone) = gone else { return Err(zbus::Error::InputOutput(Arc::new(std::io::ErrorKind::ConnectionAborted.into()))) };
                if let Ok(said) = gone.args() { person.pressed(&server, said.number, None).await }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words_at_the_end() {
        let made = |names: &[&str]| names.iter().map(|name| PathBuf::from("/d").join(name)).collect::<Vec<_>>();
        let words = |names: &[&str], missing, how| ending("Ada", "3 items", &made(names), missing, how).map(|(title, text)| format!("{title}: {text}"));
        assert_eq!(words(&["a.jpg"], 0, How::Through).unwrap(), "From Ada: a.jpg in Downloads");
        assert_eq!(words(&["a", "b"], 1, How::Lost).unwrap(), "Not everything arrived from Ada: 2 items in Downloads. 1 file is missing: the connection broke.");
        assert!(words(&[], 1, How::Lost).unwrap().starts_with("Nothing arrived from Ada: The connection broke."));
        assert_eq!(words(&["a"], 2, How::Through).unwrap(), "Not everything arrived from Ada: a in Downloads. 2 files did not come whole.");
        assert_eq!(words(&[], 3, How::TheyStopped).unwrap(), "Ada stopped sharing: 3 items did not arrive.");
        assert_eq!(words(&[], 3, How::WeStopped), None);
        assert!(words(&["a"], 2, How::DiskFull).unwrap().starts_with("The disk is full"));
        assert_eq!(bare("<b>&"), "&lt;b&gt;&amp;");
        assert_eq!(uri(std::path::Path::new("/a b/ü")), "file:///a%20b/%C3%BC");
    }
}
