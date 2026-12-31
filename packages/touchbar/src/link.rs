//! The island (DynoShell) knows what no signal tells: the sound, a timer, Do Not Disturb, whether the Mac is locked or nobody is
//! there. It says so over a socket when it changes, one JSON object a line (TouchBarLink.qml), and does what a button asks for.
//! Firefox says its tabs the same way, to a socket of ours (firefox/Bar.sys.mjs).

use std::{
    io::{Read, Write},
    os::{
        fd::{AsRawFd, RawFd},
        unix::net::{UnixListener, UnixStream},
    },
    path::PathBuf,
};

use serde_json::Value;

fn place(name: &str) -> Option<PathBuf> {
    Some(PathBuf::from(std::env::var_os("XDG_RUNTIME_DIR")?).join(name))
}

pub struct Line {
    line: UnixStream,
    rest: Vec<u8>,
}

impl Line {
    fn new(line: UnixStream) -> Option<Self> {
        line.set_nonblocking(true).ok()?;
        Some(Self { line, rest: vec![] })
    }
    pub fn island() -> Option<Self> {
        Self::new(UnixStream::connect(place("dynos-bar.sock")?).ok()?)
    }
    pub fn fd(&self) -> RawFd {
        self.line.as_raw_fd()
    }
    /// None: the other side is gone.
    pub fn read(&mut self) -> Option<Vec<Value>> {
        let mut bytes = [0u8; 4096];
        loop {
            match self.line.read(&mut bytes) {
                Ok(0) => return None,
                Ok(count) => self.rest.extend_from_slice(&bytes[..count]),
                Err(e) if e.kind() == std::io::ErrorKind::WouldBlock => break,
                Err(e) if e.kind() == std::io::ErrorKind::Interrupted => {}
                Err(_) => return None,
            }
            if self.rest.len() > 1 << 20 {
                return None;
            }
        }
        let mut all = vec![];
        while let Some(end) = self.rest.iter().position(|b| *b == b'\n') {
            let line: Vec<u8> = self.rest.drain(..=end).collect();
            all.extend(serde_json::from_slice(&line).ok());
        }
        Some(all)
    }
    pub fn say(&mut self, what: &Value) {
        let _ = self.line.write_all(format!("{what}\n").as_bytes());
    }
}

/// Where a browser tells its tabs. Only this account can reach the folder.
pub struct Door(UnixListener);

impl Door {
    pub fn open() -> Option<Self> {
        let path = place("dynos-tabs.sock")?;
        let _ = std::fs::remove_file(&path);
        let door = UnixListener::bind(path).ok()?;
        door.set_nonblocking(true).ok()?;
        Some(Self(door))
    }
    pub fn fd(&self) -> RawFd {
        self.0.as_raw_fd()
    }
    pub fn who(&self) -> Option<Line> {
        Line::new(self.0.accept().ok()?.0)
    }
}
