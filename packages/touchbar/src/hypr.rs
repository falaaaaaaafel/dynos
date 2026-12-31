//! The compositor: what is in front, and what it should do. It tells by itself; nothing is asked twice.

use std::{
    io::{Read, Write},
    os::{
        fd::{AsRawFd, RawFd},
        unix::net::UnixStream,
    },
    path::PathBuf,
    time::Duration,
};

use serde_json::Value;

pub struct Hypr {
    place: PathBuf,
    events: UnixStream,
    rest: Vec<u8>,
}

/// The names that matter, as `Hyprland` says them.
#[derive(Clone, Debug, PartialEq)]
pub enum Said {
    Window { class: String, title: String },
    Address(String),
    Title { address: String, title: String },
    Full(bool),
    Layer { name: String, open: bool },
    Desktop(i64),
    Desktops,
    /// The Dock asks to say that text is being written.
    Writes(bool),
}

impl Hypr {
    pub fn open() -> Option<Self> {
        let place = PathBuf::from(std::env::var_os("XDG_RUNTIME_DIR")?).join("hypr").join(std::env::var_os("HYPRLAND_INSTANCE_SIGNATURE")?);
        let events = UnixStream::connect(place.join(".socket2.sock")).ok()?;
        events.set_nonblocking(true).ok()?;
        Some(Self { place, events, rest: vec![] })
    }

    pub fn fd(&self) -> RawFd {
        self.events.as_raw_fd()
    }

    /// None: the compositor is gone.
    pub fn read(&mut self) -> Option<Vec<Said>> {
        let mut bytes = [0u8; 8192];
        loop {
            match self.events.read(&mut bytes) {
                Ok(0) => return None,
                Ok(count) => self.rest.extend_from_slice(&bytes[..count]),
                Err(e) if e.kind() == std::io::ErrorKind::WouldBlock => break,
                Err(e) if e.kind() == std::io::ErrorKind::Interrupted => {}
                Err(_) => return None,
            }
        }
        let mut all = vec![];
        while let Some(end) = self.rest.iter().position(|b| *b == b'\n') {
            let line: Vec<u8> = self.rest.drain(..=end).collect();
            all.extend(said(String::from_utf8_lossy(&line).trim_end()));
        }
        Some(all)
    }

    pub fn ask(&self, what: &str) -> Option<String> {
        let mut line = UnixStream::connect(self.place.join(".socket.sock")).ok()?;
        line.set_read_timeout(Some(Duration::from_millis(300))).ok()?;
        line.set_write_timeout(Some(Duration::from_millis(300))).ok()?;
        line.write_all(what.as_bytes()).ok()?;
        let mut answer = String::new();
        line.read_to_string(&mut answer).ok()?;
        Some(answer)
    }

    pub fn json(&self, what: &str) -> Option<Value> {
        serde_json::from_str(&self.ask(&format!("j/{what}"))?).ok()
    }

    /// A shortcut, as if it was typed; keys.conf says what the app gets for it.
    pub fn press(&self, chord: &str) {
        self.ask(&format!("/dynos press {chord}"));
    }

    /// The desktop listens to the names of the gestures.
    pub fn desk(&self, name: &str) {
        self.ask(&format!("/dispatch hl.dsp.event(\"dynos-gesture {name} do 0.0000\")"));
    }

    pub fn go(&self, desktop: &str) {
        self.ask(&format!("/dispatch hl.dsp.focus({{ workspace = {desktop} }})"));
    }
}

pub fn said(line: &str) -> Option<Said> {
    let (name, data) = line.split_once(">>")?;
    let hex = |s: &str| s.trim_start_matches("0x").to_string();
    Some(match name {
        "activewindow" => {
            let (class, title) = data.split_once(',').unwrap_or((data, ""));
            Said::Window { class: class.into(), title: title.into() }
        }
        "activewindowv2" => Said::Address(hex(data)),
        "windowtitlev2" => {
            let (address, title) = data.split_once(',')?;
            Said::Title { address: hex(address), title: title.into() }
        }
        "fullscreen" => Said::Full(data == "1"),
        "openlayer" => Said::Layer { name: data.into(), open: true },
        "closelayer" => Said::Layer { name: data.into(), open: false },
        "workspacev2" => Said::Desktop(data.split(',').next()?.parse().ok()?),
        "createworkspacev2" | "destroyworkspacev2" => Said::Desktops,
        "dynos" => match data.split_once(',')? {
            ("writes", on) => Said::Writes(on == "1"),
            _ => return None,
        },
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words_of_the_compositor() {
        assert_eq!(said("activewindow>>firefox,A, B — Mozilla Firefox"), Some(Said::Window { class: "firefox".into(), title: "A, B — Mozilla Firefox".into() }));
        assert_eq!(said("activewindow>>,"), Some(Said::Window { class: String::new(), title: String::new() }), "the desktop");
        assert_eq!(said("windowtitlev2>>55aa,x,y"), Some(Said::Title { address: "55aa".into(), title: "x,y".into() }));
        assert_eq!(said("openlayer>>dynos-mission"), Some(Said::Layer { name: "dynos-mission".into(), open: true }));
        assert_eq!(said("workspacev2>>3,3"), Some(Said::Desktop(3)));
        assert_eq!(said("dynos>>writes,1"), Some(Said::Writes(true)));
        assert_eq!(said("custom>>x"), None);
    }
}
