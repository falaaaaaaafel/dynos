//! The menus of the app, for the desktop: dynOS shows them in its island. The desktop asks on the session bus, at
//! `org.dynos.Menus.p<process>  /org/dynos/Menus  org.dynos.Menus`:
//!
//! - `All() -> s`, the menus as JSON: `[{ label, items }]`, an item being `{ id, label, key, checked, off }`, `{ line }` or
//!   `{ label, items }`;
//! - `Choose(s id, s value)`, one of them.
//!
//! The app keeps the menus in its own window until the desktop has asked for them once ([`taken`]), so on another desktop
//! nothing is lost.

use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc::{Receiver, channel};
use std::sync::{Arc, Mutex, PoisonError};

use serde_json::{Map, Value, json};

/// One thing in a menu, or a menu.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Entry {
    id: String,
    label: String,
    key: String,
    checked: Option<bool>,
    off: bool,
    items: Option<Vec<Entry>>,
}

impl Entry {
    /// Something to choose.
    pub fn item(id: impl Into<String>, label: impl Into<String>) -> Entry {
        Entry { id: id.into(), label: label.into(), ..Entry::default() }
    }

    /// A menu, or a menu in a menu.
    pub fn menu(label: impl Into<String>, items: Vec<Entry>) -> Entry {
        Entry { label: label.into(), items: Some(tidy(items)), ..Entry::default() }
    }

    /// A line between groups.
    pub fn line() -> Entry {
        Entry::default()
    }

    /// The shortcut in signs.
    pub fn key(mut self, key: impl Into<String>) -> Entry {
        self.key = key.into();
        self
    }

    /// A tick, or its place.
    pub fn checked(mut self, checked: Option<bool>) -> Entry {
        self.checked = checked;
        self
    }

    /// Cannot be chosen now.
    pub fn off(mut self, off: bool) -> Entry {
        self.off = off;
        self
    }

    fn is_line(&self) -> bool {
        self.label.is_empty() && self.id.is_empty() && self.items.is_none()
    }

    fn json(&self) -> Value {
        if self.is_line() {
            return json!({ "line": true });
        }
        let mut out = Map::new();
        out.insert("label".into(), self.label.clone().into());
        if let Some(items) = &self.items {
            out.insert("items".into(), items.iter().map(Entry::json).collect());
            return Value::Object(out);
        }
        out.insert("id".into(), self.id.clone().into());
        if !self.key.is_empty() {
            out.insert("key".into(), self.key.clone().into());
        }
        if let Some(checked) = self.checked {
            out.insert("checked".into(), checked.into());
        }
        if self.off {
            out.insert("off".into(), true.into());
        }
        Value::Object(out)
    }
}

/// Whether the item for `command` has a place in dynOS. It updates its apps itself, and what goes wrong in its version is not
/// for the first authors to hear about; who they are stays in About. Their page for AI agents is not in the settings.
pub fn belongs(command: &str) -> bool {
    let name = command.rsplit('.').next().unwrap_or(command);
    let update = ["checkForUpdates", "checkUpdates"].contains(&name);
    let theirs = ["help.discord", "help.github", "help.website", "help.artcraftWebsite", "help.appPage", "help.reportIssue"];
    let agents = ["edit.preferences.integrations"];
    !update && !theirs.contains(&command) && !agents.contains(&command)
}

/// No line at an end, and never two after each other.
fn tidy(items: Vec<Entry>) -> Vec<Entry> {
    let mut out: Vec<Entry> = Vec::with_capacity(items.len());
    for item in items.into_iter().filter(|item| belongs(&item.id)) {
        if !item.is_line() || out.last().is_some_and(|last| !last.is_line()) {
            out.push(item);
        }
    }
    if out.last().is_some_and(Entry::is_line) {
        out.pop();
    }
    out
}

type Choose = Arc<dyn Fn(&str) + Send + Sync>;
type Wake = Arc<dyn Fn() + Send + Sync>;

static ALL: Mutex<String> = Mutex::new(String::new());
static CHOOSE: Mutex<Option<Choose>> = Mutex::new(None);
static TAKEN: AtomicBool = AtomicBool::new(false);

/// Whether the desktop shows the menus: from the first time it asked for them.
pub fn taken() -> bool {
    TAKEN.load(Ordering::Acquire)
}

/// The menus as they are now. Call it when something in them changed.
pub fn publish(menus: &[Entry]) {
    let text = Value::from_iter(menus.iter().map(Entry::json)).to_string();
    *ALL.lock().unwrap_or_else(PoisonError::into_inner) = text;
}

/// Where a chosen id goes; the last one set counts. It is called on a thread of its own, so it has to hand the id over to
/// the thread of the window and wake it.
pub fn on_choose(choose: impl Fn(&str) + Send + Sync + 'static) {
    *CHOOSE.lock().unwrap_or_else(PoisonError::into_inner) = Some(Arc::new(choose));
}

/// Answers the desktop from now on. `wake` draws the window again: it is called when the desktop asks for the first time,
/// because the app then takes the menus out of its window. False where there is no session bus.
pub fn start(wake: impl Fn() + Send + Sync + 'static) -> bool {
    bus::start(Arc::new(wake))
}

/// [`publish`], [`on_choose`] and [`start`] in one, for an app that looks for chosen ids in every pass: they arrive here, and
/// `wake` draws the window. `None` outside dynOS and where there is no session bus.
pub fn inbox(menus: &[Entry], wake: impl Fn() + Clone + Send + Sync + 'static) -> Option<Receiver<String>> {
    if !crate::here() {
        return None;
    }
    let (send, chosen) = channel();
    let show = wake.clone();
    on_choose(move |id| {
        let _ = send.send(id.to_owned());
        show();
    });
    publish(menus);
    start(wake).then_some(chosen)
}

#[cfg(target_os = "linux")]
mod bus {
    use super::{ALL, CHOOSE, Ordering, PoisonError, TAKEN, Wake};
    use std::sync::OnceLock;
    use std::time::Duration;

    /// The island has the keyboard while its menus are open, and Wayland shows the clipboard only to the window that has the
    /// keyboard: Paste, chosen at once, would find nothing.
    const KEYBOARD_COMES_BACK: Duration = Duration::from_millis(150);

    struct Menus {
        wake: Wake,
    }

    #[zbus::interface(name = "org.dynos.Menus")]
    impl Menus {
        fn all(&self) -> String {
            if !TAKEN.swap(true, Ordering::AcqRel) {
                (self.wake)();
            }
            let all = ALL.lock().unwrap_or_else(PoisonError::into_inner).clone();
            if all.is_empty() { "[]".to_owned() } else { all }
        }

        fn choose(&self, id: String, _value: String) {
            let Some(choose) = CHOOSE.lock().unwrap_or_else(PoisonError::into_inner).clone() else { return };
            std::thread::spawn(move || {
                std::thread::sleep(KEYBOARD_COMES_BACK);
                choose(&id);
            });
        }
    }

    /// Kept for as long as the app runs.
    static CONNECTION: OnceLock<Option<zbus::blocking::Connection>> = OnceLock::new();

    pub(super) fn start(wake: Wake) -> bool {
        CONNECTION.get_or_init(|| connect(wake).inspect_err(|error| eprintln!("the menus stay in the window: {error}")).ok()).is_some()
    }

    fn connect(wake: Wake) -> zbus::Result<zbus::blocking::Connection> {
        zbus::blocking::connection::Builder::session()?
            .name(format!("org.dynos.Menus.p{}", std::process::id()))?
            .serve_at("/org/dynos/Menus", Menus { wake })?
            .build()
    }
}

#[cfg(not(target_os = "linux"))]
mod bus {
    pub(super) fn start(_: super::Wake) -> bool {
        false
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn file() -> Entry {
        Entry::menu(
            "File",
            vec![
                Entry::line(),
                Entry::item("file.open", "Open…").key("⌘O"),
                Entry::line(),
                Entry::line(),
                Entry::item("view.grid", "Grid").checked(Some(false)).off(true),
                Entry::menu("Export", vec![Entry::item("file.pdf", "PDF")]),
                Entry::line(),
                Entry::item("app.checkForUpdates", "Check for Updates…"),
            ],
        )
    }

    #[test]
    fn a_menu_is_written_as_the_island_reads_it() {
        assert_eq!(
            file().json(),
            json!({ "label": "File", "items": [
                { "id": "file.open", "label": "Open…", "key": "⌘O" },
                { "line": true },
                { "id": "view.grid", "label": "Grid", "checked": false, "off": true },
                { "label": "Export", "items": [{ "id": "file.pdf", "label": "PDF" }] },
            ] })
        );
    }

    /// Needs a session bus (the tests of dynOS run it below `dbus-run-session`); without one there is nothing to test.
    #[cfg(target_os = "linux")]
    #[test]
    fn the_desktop_reads_and_chooses() {
        if std::env::var_os("DBUS_SESSION_BUS_ADDRESS").is_none() {
            return;
        }
        let (chosen, choice) = std::sync::mpsc::channel();
        let (woken, wakes) = std::sync::mpsc::channel();
        publish(&[file()]);
        on_choose(move |id| chosen.send(id.to_owned()).unwrap());
        assert!(start(move || woken.send(()).unwrap()));
        assert!(!taken(), "nobody has asked yet");
        let bus = zbus::blocking::Connection::session().unwrap();
        let name = format!("org.dynos.Menus.p{}", std::process::id());
        let call = |method: &str, body: &(&str, &str)| {
            let reply = if method == "All" {
                bus.call_method(Some(name.as_str()), "/org/dynos/Menus", Some("org.dynos.Menus"), method, &())
            } else {
                bus.call_method(Some(name.as_str()), "/org/dynos/Menus", Some("org.dynos.Menus"), method, body)
            };
            reply.unwrap()
        };
        let all: String = call("All", &("", "")).body().deserialize().unwrap();
        assert_eq!(serde_json::from_str::<Value>(&all).unwrap(), json!([file().json()]));
        assert!(taken());
        wakes.recv_timeout(std::time::Duration::from_secs(5)).unwrap();
        call("Choose", &("file.open", "[]"));
        assert_eq!(choice.recv_timeout(std::time::Duration::from_secs(5)).unwrap(), "file.open");
    }
}
