//! What each app gets. A row holds only what the app really does: its own shortcuts, the ones of keys.conf included.
//! An app that is not here gets none; it has the light, the sound and what runs, and that is calm.

use crate::scene::{Act, Scene, Tone, World, press, sign, words};

fn fits(class: &str, names: &[&str]) -> bool {
    names.iter().any(|name| match name.strip_suffix('*') {
        Some(start) => class.starts_with(start),
        None => class == *name,
    })
}

// The groups of keys.conf (tests compare them).
const BROWSERS: &[&str] = &["firefox*", "librewolf*", "waterfox*", "zen*", "floorp*", "chromium*", "google-chrome*", "chrome-*", "brave-*", "microsoft-edge*", "vivaldi*", "opera*", "epiphany*",
    "org.mozilla.firefox*", "io.gitlab.librewolf*", "net.waterfox*", "app.zen_browser.*", "one.ablaze.floorp*", "org.torproject.*", "org.chromium.*", "com.google.chrome*", "com.brave.*",
    "com.microsoft.edge*", "com.vivaldi.*", "com.opera.*", "org.gnome.epiphany*"];
const TERMINALS: &[&str] = &["org.dynos.quantum", "kitty", "foot*", "alacritty", "org.alacritty.*", "com.mitchellh.ghostty", "org.wezfurlong.wezterm", "org.kde.konsole", "org.gnome.console", "org.gnome.ptyxis*"];
const EDITORS: &[&str] = &["code*", "codium*", "vscodium*", "cursor*", "windsurf*", "com.visualstudio.code*", "com.vscodium.*"];
const WRITING: &[&str] = &["org.dynos-crafts.theorem", "libreoffice-writer", "org.libreoffice.libreoffice.writer"];
const TABLES: &[&str] = &["org.dynos-crafts.tensor", "libreoffice-calc"];
const SLIDES: &[&str] = &["org.dynos-crafts.parallax", "libreoffice-impress"];
const NOTES: &[&str] = &["org.gnome.texteditor", "org.gnome.world.iotas"];
const DRAWING: &[&str] = &["org.dynos-crafts.chroma", "org.dynos-crafts.vector"];

/// The part of a title that says what is open, without the name of the app behind it.
pub fn subject(title: &str) -> &str {
    let cut = [" — ", " – ", " - "].iter().filter_map(|s| title.rfind(s)).max();
    cut.map_or(title, |at| &title[..at]).trim()
}

pub fn row(world: &World, scene: &mut Scene) {
    let class = world.class.to_lowercase();
    let class = class.as_str();
    let undo = || vec![press("undo-2", "Undo", "super+z"), press("redo-2", "Redo", "super+shift+z")];
    let title = |act: Act, glyph: &str, name| crate::scene::Item { name, ..words("title", subject(&world.title), act).with(glyph) };

    if class.is_empty() {
        scene.left = vec![sign("mission", "mission", Act::Desk("mission")), sign("apps", "layout-grid", Act::Desk("apps")), sign("search", "search", Act::Island("island toggle spotlight"))];
        return;
    }
    if fits(class, TERMINALS) {
        scene.left = vec![press("plus", "New tab", "super+t")];
        scene.middle = vec![words("title", subject(&world.title), Act::None).tone(Tone::Quiet)];
        scene.right = vec![press("search", "Find", "super+f"), press("delete", "Clear", "super+k"), crate::scene::Item { name: "Stop", ..words("stop", "Stop", Act::Press("super+period".into())).tone(Tone::Red) }];
        if class == "org.dynos.quantum" {
            scene.left.push(press("square-split-horizontal", "Split", "super+d"));
        }
        return;
    }
    // Somebody writes, whatever the app is.
    let rich = fits(class, WRITING) || fits(class, SLIDES) || fits(class, TABLES);
    if world.writes || rich || fits(class, NOTES) {
        scene.left = undo();
        scene.middle = vec![press("scissors", "Cut", "super+x"), press("copy", "Copy", "super+c"), press("clipboard-paste", "Paste", "super+v")];
        if rich {
            scene.middle = vec![press("bold", "Bold", "super+b"), press("italic", "Italic", "super+i"), press("underline", "Underline", "super+u")];
        }
        scene.right = vec![sign("emoji", "emoji", Act::Desk("emoji")), press("search", "Find", "super+f")];
        return;
    }
    if fits(class, BROWSERS) {
        scene.left = vec![press("chevron-left", "Back", "super+bracketleft"), press("chevron-right", "Forward", "super+bracketright"), press("refresh-cw", "Reload", "super+r")];
        scene.right = vec![press("search", "Find", "super+f"), press("plus", "New tab", "super+t")];
        scene.middle = if world.tabs.len() > 1 {
            vec![crate::scene::tabs(&world.tabs, world.tab)]
        } else {
            vec![title(Act::Press("super+l".into()), "globe", "Address").wide()]
        };
        return;
    }
    if fits(class, EDITORS) {
        scene.left = vec![press("panel-left", "Side bar", "super+b"), press("terminal", "Terminal", "ctrl+grave")];
        scene.middle = vec![title(Act::Press("super+p".into()), "file-code", "Open quickly").wide()];
        scene.right = vec![press("search", "Find", "super+f"), press("command", "All commands", "super+shift+p")];
        return;
    }
    if fits(class, DRAWING) {
        scene.left = undo();
        scene.right = vec![press("minus", "Smaller", "super+minus"), press("plus", "Larger", "super+equal"), press("maximize", "Fit", "super+0")];
        scene.middle = vec![title(Act::None, "", "").tone(Tone::Quiet)];
        return;
    }
    if class == "org.dynos.vault" {
        match &world.files {
            Some(files) => {
                let name = if files.count == 1 { files.name.clone() } else { format!("{} items", files.count) };
                scene.middle = vec![words("files", &name, Act::Press("space".into())).with(if files.count == 1 { "file" } else { "files" })];
                scene.right = vec![press("eye", "Quick Look", "space"), press("pencil", "Rename", "return"), press("copy", "Duplicate", "super+d"), press("share", "AirDrop", "super+shift+r"),
                    press("trash-2", "Move to Trash", "super+backspace").tone(Tone::Red)];
            }
            None => {
                scene.middle = vec![title(Act::None, "folder", "").tone(Tone::Quiet)];
                scene.right = vec![press("folder-plus", "New folder", "super+shift+n"), press("search", "Find", "super+f")];
            }
        }
        scene.left = vec![press("chevron-left", "Back", "super+bracketleft"), press("chevron-right", "Forward", "super+bracketright")];
        return;
    }
    if class == "org.dynos.prism" {
        scene.left = vec![press("chevron-left", "Previous", "super+up"), press("chevron-right", "Next", "super+down")];
        scene.middle = vec![title(Act::None, "image", "").tone(Tone::Quiet)];
        scene.right = vec![press("pencil-line", "Markup", "super+shift+a"), press("rotate-cw", "Rotate", "super+r"), press("crop", "Crop", "super+k"), press("sliders-horizontal", "Adjust color", "super+shift+c")];
    }
}

/// What an app is called: the last word of its class, as a name. "org.dynos-crafts.Theorem" is Theorem.
pub fn name(class: &str) -> String {
    let last = class.rsplit('.').next().unwrap_or(class);
    let mut letters = last.chars();
    letters.next().map(|c| c.to_uppercase().collect::<String>() + letters.as_str()).unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::scene::{Item, compose};

    fn all(world: &World) -> Vec<Item> {
        let s = compose(world);
        s.left.into_iter().chain(s.middle).chain(s.right).collect()
    }

    #[test]
    fn titles_and_names() {
        assert_eq!(subject("Golden ratio - Wikipedia — Mozilla Firefox"), "Golden ratio - Wikipedia");
        assert_eq!(subject("Letter"), "Letter");
        assert_eq!(name("org.dynos-crafts.Theorem"), "Theorem");
        assert_eq!(name("firefox"), "Firefox");
    }

    #[test]
    fn a_browser_shows_its_tabs_when_it_says_them() {
        let mut w = World { class: "firefox".into(), title: "A — Mozilla Firefox".into(), ..World::default() };
        assert!(all(&w).iter().any(|i| i.face.words == "A"));
        w.tabs = vec!["A".into(), "B".into()];
        assert!(all(&w).iter().any(|i| i.id == "pick tab") && !all(&w).iter().any(|i| i.id == "title"));
    }

    #[test]
    fn an_app_that_is_not_known_gets_nothing_that_may_not_work() {
        assert!(all(&World { class: "org.example.App".into(), title: "App".into(), ..World::default() }).is_empty());
    }

    #[test]
    fn a_locked_mac_says_nothing() {
        let w = World { class: "firefox".into(), title: "Secret".into(), tabs: vec!["Secret".into(), "B".into()], locked: true, command: true, ..World::default() };
        assert!(!format!("{:?}", compose(&w)).contains("Secret"));
    }
}
