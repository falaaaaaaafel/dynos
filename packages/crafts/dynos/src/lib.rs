//! What an app of the Craft suite needs to be at home in dynOS. Nothing here changes an app until [`start`] is called, so
//! the tests of the projects themselves see their own look.

pub mod bar;
pub mod encode;
pub mod look;
pub mod menus;
pub mod palette;
pub mod signs;

use std::sync::atomic::{AtomicBool, Ordering};

static WINDOW: AtomicBool = AtomicBool::new(false);

/// Called once by the app's `main`, before its first window.
pub fn start() {
    WINDOW.store(true, Ordering::Relaxed);
    signs::turn_on();
}

/// For the command-line programs, which only tests use: with `DYNOS_APP` in the environment they work as the app does in dynOS.
pub fn start_if_asked() {
    if std::env::var_os("DYNOS_APP").is_some() {
        signs::turn_on();
    }
}

/// Whether this is the app with its window, which stays open while something is made in the background.
pub fn in_window() -> bool {
    WINDOW.load(Ordering::Relaxed)
}

/// Whether [`start`] was called: the app runs as a part of dynOS.
pub fn here() -> bool {
    signs::on()
}

/// What About writes after the version: which project the app is based on. The build names it (`DYNOS_BASED_ON`), so that
/// giving the app its name in dynOS cannot take it away.
pub fn about(version: impl Into<String>) -> String {
    let version = version.into();
    match option_env!("DYNOS_BASED_ON") {
        Some(project) if here() => format!("{version}\nBased on {project} by the ArtCraft Team, changed for dynOS."),
        _ => version,
    }
}

/// What the window is called in dynOS: its document and whether that has changes, or the app when nothing is open. The title
/// bar and the list of the windows show it; which app it is, they say themselves. `None` outside of dynOS.
pub fn title(app: &str, document: Option<&str>, edited: bool) -> Option<String> {
    here().then(|| match document {
        Some(document) if edited => format!("{document} \u{2014} Edited"),
        Some(document) => document.to_owned(),
        None => app.to_owned(),
    })
}

/// Lets the calling thread and what it starts stand back: the window and the sound come first while it works.
pub fn stand_back() {
    #[cfg(target_os = "linux")]
    if here() {
        // Refused, it works as before.
        let _ = rustix::process::nice(10);
    }
}

/// How many bytes may still be written where `path` is, or `None` when the system does not say.
pub fn free_space(path: &std::path::Path) -> Option<u64> {
    #[cfg(target_os = "linux")]
    return rustix::fs::statvfs(path).ok().map(|disk| disk.f_bavail.saturating_mul(disk.f_frsize));
    #[cfg(not(target_os = "linux"))]
    {
        let _ = path;
        None
    }
}
