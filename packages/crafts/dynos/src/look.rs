//! Light or dark and the accent, as the user chose them in the settings of dynOS: `~/.local/state/dynos/look.json`, the
//! file our own apps follow too. The settings portal has no answer for light there (it says "no preference"), and none for
//! the accent.
//!
//! There is no timer. [`watch`] waits in the kernel for a new file, tells the window to draw, and the next question reads
//! the file. Between two changes no file is touched.

use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Mutex, Once, PoisonError};

/// An sRGB colour.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Rgb(pub u8, pub u8, pub u8);

/// The accent of dynOS until the user chooses another.
pub const BLUE: Rgb = Rgb(0x0a, 0x84, 0xff);

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
struct Look {
    dark: Option<bool>,
    accent: Option<Rgb>,
}

/// What was read last, and the number of the change it was read for.
static LAST: Mutex<(u64, Look)> = Mutex::new((0, Look { dark: None, accent: None }));

/// How often the file changed, counted from one so that the first question reads it.
static CHANGES: AtomicU64 = AtomicU64::new(1);

/// The user's accent, or `None` where dynOS keeps no look (another desktop, a test).
pub fn accent() -> Option<Rgb> {
    look().accent
}

/// Whether the desktop is dark, or `None` where dynOS keeps no look.
pub fn dark() -> Option<bool> {
    look().dark
}

/// Rises with every change of the look, for what is worked out from it and kept. Nothing changes outside dynOS.
pub fn changes() -> u64 {
    if crate::here() { CHANGES.load(Ordering::Acquire) } else { 0 }
}

/// Calls `wake` after every change of the look, from a thread of its own that sleeps in between. Only the first call counts.
pub fn watch(wake: impl Fn() + Send + 'static) {
    static STARTED: Once = Once::new();
    if !crate::here() {
        return;
    }
    STARTED.call_once(|| {
        let Some(folder) = file().and_then(|file| file.parent().map(Path::to_owned)) else { return };
        // Without the thread the app keeps the look it started with.
        let _ = std::thread::Builder::new().name("dynos-look".into()).spawn(move || {
            follow(&folder, || {
                CHANGES.fetch_add(1, Ordering::AcqRel);
                wake();
            });
        });
    });
}

/// Calls `changed` whenever the look in `folder` was written or put in place of the last one; returns when it cannot watch.
#[cfg(target_os = "linux")]
fn follow(folder: &Path, changed: impl Fn()) {
    use rustix::fs::inotify::{self, CreateFlags, Reader, WatchFlags};
    use rustix::io::Errno;
    let Ok(watch) = inotify::init(CreateFlags::CLOEXEC) else { return };
    // The settings write a new file and move it over the old one, so the folder is watched and not the file.
    if inotify::add_watch(&watch, folder, WatchFlags::CLOSE_WRITE | WatchFlags::MOVED_TO).is_err() {
        return;
    }
    let mut buffer = [std::mem::MaybeUninit::uninit(); 4096];
    let mut events = Reader::new(&watch, &mut buffer);
    loop {
        match events.next() {
            // The shell keeps other files there too.
            Ok(event) if event.file_name().is_some_and(|name| name.to_bytes() == b"look.json") => changed(),
            Ok(_) | Err(Errno::INTR) => {}
            Err(_) => return,
        }
    }
}

#[cfg(not(target_os = "linux"))]
fn follow(_: &Path, _: impl Fn()) {}

fn look() -> Look {
    if !crate::here() {
        return Look::default();
    }
    let now = CHANGES.load(Ordering::Acquire);
    let mut last = LAST.lock().unwrap_or_else(PoisonError::into_inner);
    if last.0 != now {
        *last = (now, file().map_or(last.1, |file| read(&file, last.1)));
    }
    last.1
}

fn file() -> Option<PathBuf> {
    let set = |name: &str| std::env::var_os(name).filter(|value| !value.is_empty()).map(PathBuf::from);
    let state = set("XDG_STATE_HOME").or_else(|| Some(set("HOME")?.join(".local/state")))?;
    Some(state.join("dynos/look.json"))
}

/// The look in `file`. No file, half a file or a missing value keeps what was there.
fn read(file: &Path, last: Look) -> Look {
    let Some(look) = std::fs::read(file).ok().and_then(|text| serde_json::from_slice::<serde_json::Value>(&text).ok()) else { return last };
    Look {
        dark: look.get("dark").and_then(serde_json::Value::as_bool).or(last.dark),
        accent: look.get("accent").and_then(serde_json::Value::as_str).and_then(Rgb::parse).or(last.accent),
    }
}

impl Rgb {
    /// Reads `#rrggbb`.
    pub fn parse(text: &str) -> Option<Rgb> {
        let digits = text.strip_prefix('#').filter(|digits| digits.len() == 6 && digits.is_ascii())?;
        let part = |at: usize| u8::from_str_radix(&digits[at..at + 2], 16).ok();
        Some(Rgb(part(0)?, part(2)?, part(4)?))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("craft-dynos-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&folder).unwrap();
        folder
    }

    #[test]
    fn a_colour_is_six_digits_after_a_hash() {
        assert_eq!(Rgb::parse("#0a84ff"), Some(BLUE));
        for wrong in ["0a84ff", "#0a84f", "#0a84ffff", "#0a84fg", "#", "", "#ä84ff"] {
            assert_eq!(Rgb::parse(wrong), None, "{wrong}");
        }
    }

    #[test]
    fn the_look_follows_the_file_and_outlasts_half_a_file() {
        let folder = folder("look");
        let file = folder.join("look.json");
        let first = read(&file, Look::default());
        assert_eq!(first, Look::default(), "no file, no look");
        let read = |text: &str, last: Look| {
            std::fs::write(&file, text).unwrap();
            super::read(&file, last)
        };
        let orange = read(r##"{"dark":true,"accent":"#ff9500"}"##, first);
        assert_eq!(orange, Look { dark: Some(true), accent: Some(Rgb(0xff, 0x95, 0x00)) });
        assert_eq!(read(r##"{"dark":false,"acc"##, orange), orange, "half a file keeps the last look");
        assert_eq!(read(r#"{"dark":false}"#, orange), Look { dark: Some(false), ..orange });
        std::fs::remove_dir_all(&folder).unwrap();
    }

    #[cfg(target_os = "linux")]
    #[test]
    fn a_look_moved_into_place_is_noticed_and_other_files_are_not() {
        use std::sync::mpsc::channel;
        use std::time::Duration;
        let folder = folder("watch");
        let (tell, told) = channel();
        std::thread::spawn({
            let folder = folder.clone();
            move || follow(&folder, || tell.send(()).unwrap_or(()))
        });
        // The watch starts some moment after the thread, so the file is moved until it is noticed.
        let noticed = (0..100).any(|_| {
            std::fs::write(folder.join("new"), "{}").unwrap();
            std::fs::rename(folder.join("new"), folder.join("look.json")).unwrap();
            told.recv_timeout(Duration::from_millis(100)).is_ok()
        });
        assert!(noticed);
        while told.recv_timeout(Duration::from_millis(300)).is_ok() {}
        std::fs::write(folder.join("other.json"), "{}").unwrap();
        assert!(told.recv_timeout(Duration::from_millis(300)).is_err(), "a file that is not the look");
        std::fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn there_is_no_look_before_the_app_starts() {
        assert_eq!((dark(), accent(), changes()), (None, None, 0));
    }
}
