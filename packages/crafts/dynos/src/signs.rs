//! The signs of the keys. dynOS shows Command where other systems name another key: its keyboard map turns Command into the
//! key these apps listen to, so only the text differs. A few shortcuts the desktop keeps for itself, as ⌘M, which puts the
//! window in the Dock: there the app is reached with another key, and that one is shown ([`held`]).

use std::sync::atomic::{AtomicBool, Ordering};

static ON: AtomicBool = AtomicBool::new(false);

/// Whether the app has a command of its own on the key that ends an app elsewhere.
static Q_IS_A_COMMAND: AtomicBool = AtomicBool::new(false);

/// Whether the arrows and the delete keys come with Command and with Option as they were pressed (`group studio` in keys.conf).
static ARROWS_AS_PRESSED: AtomicBool = AtomicBool::new(false);

/// Shift, Option, the keys, and what a person holds in place of Command. The list of the whole desktop is
/// profile/airootfs/usr/share/dynos/keys/taken.json; tests/crafts/words_test.py compares the two.
const TAKEN: [(bool, bool, &str, char); 6] = [
    (false, false, "tab space grave h m period", '⌃'),
    (false, false, "left right up down backspace delete", '⌥'),
    (true, false, "tab grave space q 2 3 4 5", '⌃'),
    (true, false, "left right up down", '⌥'),
    (false, true, "h d c n q t escape space return equal minus 8", '⌃'),
    (true, true, "3 4 c v w", '⌃'),
];

/// For an app that does something else with the key Q than to end: ⌘Q is always the desktop's.
pub fn q_is_a_command() {
    Q_IS_A_COMMAND.store(true, Ordering::Relaxed);
}

pub(crate) fn turn_on() {
    ON.store(true, Ordering::Relaxed);
    ARROWS_AS_PRESSED.store(option_env!("DYNOS_BASED_ON").is_some_and(cuts_or_draws), Ordering::Relaxed);
}

/// The apps that cut or draw have commands of their own on Option with an arrow, to nudge and to trim. In all others that is
/// what moves by a word in a text, and what they hear as Control with an arrow.
fn cuts_or_draws(project: &str) -> bool {
    ["PhotoCraft", "FilmCraft", "VectorCraft", "EffectCraft"].iter().any(|app| project.starts_with(app))
}

/// Whether the app shows the signs of dynOS.
pub fn on() -> bool {
    ON.load(Ordering::Relaxed)
}

/// `text` with every shortcut it is made of in signs (`Ctrl+Shift+S` becomes `⇧⌘S`), or as it is while [`on`] is false.
/// For the apps that write shortcuts themselves. Text that is not a shortcut stays as it is.
pub fn shown(text: &str) -> String {
    if on() { signs(text) } else { text.to_owned() }
}

/// The sign of one key on its own, or a shortcut in signs: `Alt` is `⌥` here, where [`shown`] leaves the word to the text
/// around it.
pub fn key(text: &str) -> String {
    match text {
        text if !on() => text.to_owned(),
        "Alt" | "Option" => prefix(false, true, false, false),
        "Shift" => prefix(false, false, true, false),
        "Enter" | "Return" | "Delete" | "Backspace" | "Escape" | "Tab" => key_sign(text).to_owned(),
        text => signs(text),
    }
}

/// Two presses after each other are written with a space, choices with a comma or a slash.
fn signs(text: &str) -> String {
    for between in [", ", " / ", " or "] {
        if let Some((first, rest)) = text.split_once(between) {
            return format!("{}{between}{}", signs(first), signs(rest));
        }
    }
    let mut out = String::new();
    for (at, word) in text.split(' ').enumerate() {
        if at > 0 {
            out.push(' ');
        }
        out.push_str(&chord(word).unwrap_or_else(|| word.to_owned()));
    }
    out
}

/// One chord such as `Ctrl+Alt+Shift+=`; `None` when it does not start with a modifier.
fn chord(text: &str) -> Option<String> {
    let (mut control, mut option, mut shift, mut command) = (false, false, false, false);
    let mut rest = text;
    while let Some((name, after)) = rest.split_once('+') {
        match name {
            "Ctrl" | "Control" | "Cmd" | "Command" | "Primary" => command = true,
            "Super" | "Meta" | "Win" => control = true,
            "Alt" | "Option" => option = true,
            "Shift" => shift = true,
            _ => break,
        }
        rest = after;
    }
    // `Ctrl` alone, as in "hold Ctrl", is a key too.
    let key = match rest {
        "Ctrl" | "Cmd" => return Some(prefix(control, option, shift, true)),
        "Alt" if rest.len() < text.len() => return Some(prefix(control, true, shift, command)),
        "Shift" if rest.len() < text.len() => return Some(prefix(control, option, true, command)),
        key => key,
    };
    let modified = control || option || shift || command;
    modified.then(|| held(control, option, shift, command, key_sign(key)) + key_sign(key))
}

/// The modifiers a person holds for a chord that the app hears as these, by the sign of its key.
pub fn held(control: bool, option: bool, shift: bool, command: bool, key: &str) -> String {
    let lower = key.to_ascii_lowercase();
    let name = match key {
        "⇥" | "Tab" => "tab",
        "␣" | "Space" => "space",
        "`" => "grave",
        "." => "period",
        "←" => "left",
        "→" => "right",
        "↑" => "up",
        "↓" => "down",
        "⌫" => "backspace",
        "⌦" => "delete",
        "⎋" => "escape",
        "↩" | "⏎" => "return",
        "=" => "equal",
        "-" => "minus",
        _ => lower.as_str(),
    };
    let taken = TAKEN.iter().find(|(with_shift, with_option, keys, _)| (*with_shift, *with_option) == (shift, option) && keys.split(' ').any(|key| key == name));
    let q = name == "q" && !shift && !option && Q_IS_A_COMMAND.load(Ordering::Relaxed);
    let taken = taken.map(|(.., instead)| *instead).filter(|instead| *instead != '⌥' || !ARROWS_AS_PRESSED.load(Ordering::Relaxed));
    match taken.or(q.then_some('⌃')) {
        Some('⌥') if command => prefix(control, true, shift, false),
        Some(_) if command => prefix(true, option, shift, false),
        _ => prefix(control, option, shift, command),
    }
}

/// The names of the modifiers in `signs`, for a screen reader.
pub fn names(signs: &str) -> Vec<&'static str> {
    signs.chars().filter_map(|sign| Some(match sign {
        '⌃' => "Control",
        '⌥' => "Option",
        '⇧' => "Shift",
        '⌘' => "Command",
        _ => return None,
    })).collect()
}

/// The modifiers in the order of the Mac.
pub fn prefix(control: bool, option: bool, shift: bool, command: bool) -> String {
    [(control, "⌃"), (option, "⌥"), (shift, "⇧"), (command, "⌘")].iter().filter(|(on, _)| *on).map(|(_, sign)| *sign).collect()
}

/// The sign of a key by the name people read.
fn key_sign(name: &str) -> &str {
    match name {
        "Enter" | "Return" => "↩",
        "Backspace" => "⌫",
        "Delete" | "Del" => "⌦",
        "Escape" | "Esc" => "⎋",
        "Tab" => "⇥",
        "Up" => "↑",
        "Down" => "↓",
        "Left" => "←",
        "Right" => "→",
        other => other,
    }
}

/// The sign of a key by its W3C code (`KeyS`, `Digit1`, `BracketLeft`).
pub fn code_sign(code: &str) -> &str {
    if let Some(letter) = code.strip_prefix("Key").or_else(|| code.strip_prefix("Digit")) {
        return letter;
    }
    match code {
        "Minus" => "-",
        "Equal" => "=",
        "BracketLeft" => "[",
        "BracketRight" => "]",
        "Backslash" => "\\",
        "Semicolon" => ";",
        "Quote" => "'",
        "Backquote" => "`",
        "Comma" => ",",
        "Period" => ".",
        "Slash" => "/",
        "PageUp" => "⇞",
        "PageDown" => "⇟",
        "Home" => "↖",
        "End" => "↘",
        other => key_sign(other.strip_prefix("Arrow").unwrap_or(other)),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shortcuts_become_signs() {
        for (text, sign) in [
            ("Ctrl+S", "⌘S"),
            ("Ctrl+Shift+S", "⇧⌘S"),
            ("Shift+Ctrl+Alt+Delete", "⌥⇧⌘⌦"),
            ("Ctrl++", "⌘+"),
            ("Ctrl+Enter", "⌘↩"),
            ("Alt+F4", "⌥F4"),
            ("Ctrl+K Ctrl+S", "⌘K ⌘S"),
            ("Ctrl+Y, F4", "⌘Y, F4"),
            ("Ctrl+Z / Ctrl+Y", "⌘Z / ⌘Y"),
            ("hold Ctrl", "hold ⌘"),
            ("Ctrl+Alt", "⌥⌘"),
        ] {
            assert_eq!(signs(text), sign, "{text}");
        }
    }

    #[test]
    fn the_desktop_keeps_some_for_itself() {
        for (text, sign) in [
            ("Ctrl+M", "⌃M"),
            ("Ctrl+H", "⌃H"),
            ("Ctrl+Alt+C", "⌃⌥C"),
            ("Ctrl+Shift+M", "⇧⌘M"),
            ("Ctrl+Left", "⌥←"),
            ("Ctrl+Shift+Left", "⌥⇧←"),
            ("Ctrl+Alt+Left", "⌥⌘←"),
            ("Ctrl+Backspace", "⌥⌫"),
            ("Alt+Left", "⌥←"),
            ("Ctrl+.", "⌃."),
            ("Ctrl+Q", "⌘Q"),
        ] {
            assert_eq!(signs(text), sign, "{text}");
        }
        assert_eq!(names("⌃⌥"), ["Control", "Option"]);
    }

    #[test]
    fn four_apps_hear_the_arrows_as_they_are_pressed() {
        let found: Vec<_> = ["WordCraft 1", "GridCraft 1", "DeckCraft 1", "PhotoCraft 1", "FilmCraft 1", "VectorCraft 1", "EffectCraft 1"].map(cuts_or_draws).into();
        assert_eq!(found, [false, false, false, true, true, true, true]);
    }

    #[test]
    fn other_text_stays() {
        for text in ["", "F5", "A+B", "Shift", "Alternative", "C++", "1 + 2", "Enter"] {
            assert_eq!(signs(text), text);
        }
    }

    #[test]
    fn codes_become_signs() {
        for (code, sign) in [("KeyS", "S"), ("Digit1", "1"), ("BracketLeft", "["), ("ArrowLeft", "←"), ("F5", "F5"), ("Enter", "↩"), ("Comma", ",")] {
            assert_eq!(code_sign(code), sign);
        }
    }

    #[test]
    fn nothing_changes_before_the_app_starts() {
        assert_eq!(shown("Ctrl+S"), "Ctrl+S");
    }
}
