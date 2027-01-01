//! A command typed behind ">": what it writes is told while it runs, and it can be stopped with all that it started.

use std::{io::Read, os::unix::process::CommandExt, process::{Command, Stdio}, sync::{Arc, Mutex, mpsc}, thread, time::{Duration, Instant}};

const MOST: usize = 200_000; // of what it writes; the rest is counted, not kept

#[derive(Default)]
pub struct Run { group: Arc<Mutex<Option<i32>>> }

impl Run {
    pub fn stop(&self) { if let Some(g) = *self.group.lock().unwrap_or_else(|e| e.into_inner()) { unsafe { libc::kill(-g, libc::SIGTERM); } } }

    /// `tell(text, done, code)`: the text is all of it so far.
    pub fn start(&mut self, command: &str, home: &str, tell: impl Fn(&str, bool, i32) + Send + 'static) {
        self.stop();
        self.group = Arc::default();
        let shell = std::env::var("SHELL").ok().filter(|s| s.ends_with("sh")).unwrap_or("/bin/sh".into());
        let (group, command, home) = (self.group.clone(), command.to_string(), home.to_string());
        thread::spawn(move || {
            let mut c = Command::new(shell);
            // Both on one pipe, in the order in which they were written.
            c.arg("-c").arg(format!("exec 2>&1\n{command}")).current_dir(home).env("TERM", "dumb").env("NO_COLOR", "1").stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::null()).process_group(0);
            let mut child = match c.spawn() { Ok(c) => c, Err(e) => return tell(&e.to_string(), true, 127) };
            *group.lock().unwrap_or_else(|e| e.into_inner()) = Some(child.id() as i32);
            let (send, get) = mpsc::channel::<Vec<u8>>();
            if let Some(mut out) = child.stdout.take() { thread::spawn(move || { let mut b = [0u8; 8192]; while let Ok(n) = out.read(&mut b) { if n == 0 || send.send(b[..n].to_vec()).is_err() { break } } }); }
            let (mut all, mut told, mut open, mut new) = (Vec::new(), Instant::now() - Duration::from_secs(1), true, false);
            let code = loop {
                if open {
                    match get.recv_timeout(Duration::from_millis(40)) { Ok(b) => { if all.len() < MOST { all.extend(b); new = true } } Err(mpsc::RecvTimeoutError::Disconnected) => open = false, _ => {} }
                } else { thread::sleep(Duration::from_millis(15)) }
                if new && told.elapsed() > Duration::from_millis(80) { tell(&shown(&all), false, 0); told = Instant::now(); new = false }
                // What it left running in the background may keep the pipe: that is not waited for.
                if let Ok(Some(s)) = child.try_wait() {
                    while let Ok(b) = get.recv_timeout(Duration::from_millis(20)) { if all.len() < MOST { all.extend(b) } }
                    break s.code().unwrap_or(130);
                }
            };
            *group.lock().unwrap_or_else(|e| e.into_inner()) = None;
            tell(&shown(&all), true, code);
        });
    }
}

/// Without the signs that only a terminal understands.
fn shown(all: &[u8]) -> String {
    let text = String::from_utf8_lossy(&all[..all.len().min(MOST)]);
    let (mut out, mut c) = (String::with_capacity(text.len()), text.chars().peekable());
    while let Some(x) = c.next() {
        match x {
            '\u{1b}' => match c.next() { Some('[') => { while c.next().is_some_and(|y| !('@'..='~').contains(&y)) {} } Some(']') => { while c.next().is_some_and(|y| y != '\u{7}' && y != '\u{1b}') {} } _ => {} },
            '\r' if c.peek() != Some(&'\n') => { let line = out.rfind('\n').map_or(0, |i| i + 1); out.truncate(line) }
            '\r' | '\0' => {}
            _ => out.push(x),
        }
    }
    out.trim_end().to_string()
}

#[cfg(test)]
mod tests {
    use super::*;
    fn all(command: &str, stop: bool) -> (String, i32, Duration) {
        let (s, g) = mpsc::channel();
        let (mut r, t) = (Run::default(), Instant::now());
        r.start(command, "/", move |text, done, code| if done { let _ = s.send((text.to_string(), code)); });
        if stop { thread::sleep(Duration::from_millis(200)); r.stop() }
        let (text, code) = g.recv_timeout(Duration::from_secs(8)).unwrap();
        (text, code, t.elapsed())
    }
    #[test]
    fn commands() {
        assert_eq!(all("echo one; echo two >&2; exit 3", false).0, "one\ntwo"); assert_eq!(all("exit 3", false).1, 3);
        assert!(all("sleep 30; echo no", true).2 < Duration::from_secs(3));
        assert!(all("sleep 5 & echo yes", false).2 < Duration::from_secs(2));
        assert_eq!(all("yes | head -c 900000 | wc -c", false).0.trim(), "900000"); assert!(all("yes | head -c 900000", false).0.len() <= MOST);
    }
    #[test]
    fn plain_text() { assert_eq!(shown(b"\x1b[31mred\x1b[0m\r\n10%\r20%\n\xff"), "red\n20%\n\u{fffd}"); }
}
