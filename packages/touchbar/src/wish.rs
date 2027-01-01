//! What the person chose in the settings: ~/.config/dynos/touchbar.json. It counts as soon as it is written.

use std::path::PathBuf;

use serde_json::Value;

use crate::scene::{Act, Face, Level, Own, Page};

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Lamp {
    Dim,
    Bright,
    /// As light as the keys are.
    Keys,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Wish {
    pub strip: Vec<Own>,
    /// F1 to F12 show, and fn brings the rest.
    pub keys_first: bool,
    /// So many seconds after the bar was used last it goes dark; 0: never.
    pub lit: f64,
    pub lamp: Lamp,
    pub click: bool,
}

/// The buttons that can be chosen. The settings have the same names (TouchBar.js; its test compares them).
pub const KNOWN: &[(&str, &str, Act)] = &[
    ("light", "sun", Act::Slide(Level::Light)),
    ("sound", "volume-2", Act::Slide(Level::Sound)),
    ("keys", "keylight", Act::Slide(Level::Keys)),
    ("mission", "mission", Act::Desk("mission")),
    ("desktop", "monitor", Act::Desk("desktop")),
    ("apps", "layout-grid", Act::Desk("apps")),
    ("emoji", "emoji", Act::Page(Page::Emoji)),
    ("search", "search", Act::Desk("apps")),
    ("control", "settings-2", Act::Island("island toggle control-centre")),
    ("notifications", "inbox", Act::Island("island toggle notifications")),
    ("dnd", "bell-off", Act::Island("toggles dnd")),
    ("dark", "moon", Act::Island("toggles darkmode")),
    ("awake", "eye", Act::Island("toggles caffeine")),
    ("lock", "lock", Act::Island("lock lock")),
    ("screenshot", "camera", Act::Island("capture bar")),
    ("play", "play", Act::Media("PlayPause")),
    ("next", "skip-forward", Act::Media("Next")),
    ("previous", "skip-back", Act::Media("Previous")),
    ("mute", "volume-x", Act::Mute),
];
pub const FIRST: [&str; 3] = ["light", "sound", "dynio"];
pub const MOST: usize = 5;

fn button(of: &Value) -> Option<Own> {
    if let Some(id) = of.as_str() {
        if id == "dynio" {
            return Some(Own { face: Face { sign: "dynio".into(), words: String::new() }, act: Act::Run("dynio listen".into()) });
        }
        let (_, sign, act) = KNOWN.iter().find(|(name, _, _)| *name == id)?;
        return Some(Own { face: Face { sign: (*sign).into(), words: String::new() }, act: act.clone() });
    }
    let (label, run) = (of["label"].as_str()?.trim(), of["run"].as_str()?.trim());
    (!label.is_empty() && !run.is_empty()).then(|| Own { face: Face { sign: String::new(), words: label.chars().take(12).collect() }, act: Act::Run(run.into()) })
}

impl Wish {
    pub fn read(text: &str) -> Self {
        let all: Value = serde_json::from_str(text).unwrap_or(Value::Null);
        let strip = match all["strip"].as_array() {
            Some(some) => some.iter().filter_map(button).take(MOST).collect(),
            None => FIRST.iter().filter_map(|id| button(&Value::from(*id))).collect(),
        };
        Self {
            strip,
            keys_first: all["first"] == "keys",
            lit: all["lit"].as_f64().filter(|s| *s == 0.0 || (5.0..=3600.0).contains(s)).unwrap_or(60.0),
            lamp: match all["lamp"].as_str() {
                Some("dim") => Lamp::Dim,
                Some("bright") => Lamp::Bright,
                _ => Lamp::Keys,
            },
            click: all["click"].as_bool().unwrap_or(true),
        }
    }
}

pub fn folder() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME").filter(|p| !p.is_empty()).map_or_else(|| PathBuf::from(std::env::var_os("HOME").unwrap_or_default()).join(".config"), PathBuf::from).join("dynos")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn nothing_written_or_nonsense_is_the_usual() {
        for text in ["", "{}", "nonsense", "[1]"] {
            let w = Wish::read(text);
            assert_eq!((w.strip.len(), w.keys_first, w.lit, w.lamp, w.click), (3, false, 60.0, Lamp::Keys, true), "{text}");
        }
    }

    #[test]
    fn what_was_chosen() {
        let w = Wish::read(r#"{"strip":["sound","nobody knows",{"label":"Letters","run":"theorem"},{"label":"","run":"x"}],"first":"keys","lit":0,"lamp":"dim","click":false}"#);
        assert_eq!(w.strip.len(), 2);
        assert_eq!(w.strip[1], Own { face: Face { sign: String::new(), words: "Letters".into() }, act: Act::Run("theorem".into()) });
        assert_eq!((w.keys_first, w.lit, w.lamp, w.click), (true, 0.0, Lamp::Dim, false));
        assert!(Wish::read(r#"{"strip":[]}"#).strip.is_empty(), "none is a choice too");
        assert_eq!(Wish::read(r#"{"lit":2}"#).lit, 60.0);
    }

    #[test]
    fn old_names_still_count() {
        let w = Wish::read(r#"{"strip":["search","emoji"]}"#);
        assert_eq!(w.strip.iter().map(|o| o.act.clone()).collect::<Vec<_>>(), [Act::Desk("apps"), Act::Page(Page::Emoji)]);
    }

    #[test]
    fn every_button_has_its_sign() {
        assert!(KNOWN.iter().all(|(_, sign, _)| crate::svg::shape(sign).is_some()));
    }
}
