//! What the bar shows. `World` is all that is known at the moment, `compose` makes the row from it: nothing else decides.
//!
//! Every row reads the same way. On the left is what goes back, in the middle what you are working on, on the right what can be
//! done with it. Beside them, always in the same places: esc, what runs by itself (music, a timer), and the light and the sound.

use std::rc::Rc;

use crate::{apps, emoji::Row};

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Level {
    Light,
    Sound,
    Keys,
}

#[derive(Clone, Debug, PartialEq)]
pub enum Act {
    None,
    /// A shortcut for the app in front, as it is on the keyboard: the compositor tells the app what it understands.
    Press(String),
    /// A key of the bar itself (esc, F1): down as long as the finger is.
    Key(u16),
    /// "mission", "desktop", "apps", "emoji" (where the bar has no pictures of its own): the desktop listens to these names already, for the gestures.
    Desk(&'static str),
    /// Words for the island.
    Island(&'static str),
    /// A command of the person's own.
    Run(String),
    Media(&'static str),
    Timer(&'static str),
    Slide(Level),
    Mute,
    Page(Page),
    /// A cell of a row of them (a tab, a desktop, a way to take a picture).
    Cell(&'static str),
    /// The line of the song.
    Seek,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub enum Page {
    #[default]
    App,
    More,
    Media,
    Timer,
    Emoji,
    Slide(LevelPage),
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct LevelPage(pub Level);

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Face {
    pub sign: String,
    pub words: String,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub enum Tone {
    #[default]
    Plain,
    /// Said, not offered.
    Quiet,
    /// The one that is meant.
    Main,
    /// It ends or removes something.
    Red,
}

#[derive(Clone, Debug, PartialEq)]
pub enum Kind {
    Button,
    /// Cells beside one another, one of them chosen. A finger goes along them.
    Pick { cells: Vec<Face>, at: Option<usize>, does: &'static str },
    /// A line for a value, 0 to 1. `whole` seconds long if it is time.
    Line { value: f64, head: String, tail: String, runs: bool },
    /// Emoji beside one another, longer than there is room: a finger moves it.
    Emoji(Rc<Row>),
}

#[derive(Clone, Debug, PartialEq)]
pub struct Item {
    /// The same thing has the same name in every row: then it stays where it is, or goes to its new place.
    pub id: String,
    pub face: Face,
    pub act: Act,
    pub kind: Kind,
    pub tone: Tone,
    pub on: bool,
    /// It takes the room that is left.
    pub wide: bool,
    /// Said when Command is held: what it is called.
    pub name: &'static str,
}

pub fn item(id: &str, face: Face, act: Act) -> Item {
    Item { id: id.to_string(), face, act, kind: Kind::Button, tone: Tone::Plain, on: false, wide: false, name: "" }
}
pub fn sign(id: &str, sign: &str, act: Act) -> Item {
    item(id, Face { sign: sign.to_string(), ..Face::default() }, act)
}
pub fn words(id: &str, words: &str, act: Act) -> Item {
    item(id, Face { words: words.to_string(), ..Face::default() }, act)
}
/// A shortcut of the app in front.
pub fn press(glyph: &str, name: &'static str, chord: &str) -> Item {
    Item { name, ..sign(&format!("press {chord}"), glyph, Act::Press(chord.to_string())) }
}

impl Item {
    pub fn tone(self, tone: Tone) -> Self {
        Self { tone, ..self }
    }
    pub fn on(self, on: bool) -> Self {
        Self { on, ..self }
    }
    pub fn wide(self) -> Self {
        Self { wide: true, ..self }
    }
    pub fn with(mut self, sign: &str) -> Self {
        self.face.sign = sign.to_string();
        self
    }
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Scene {
    pub left: Vec<Item>,
    pub middle: Vec<Item>,
    pub right: Vec<Item>,
    pub chips: Vec<Item>,
    pub strip: Vec<Item>,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Media {
    pub title: String,
    pub artist: String,
    /// Seconds; `length` is 0 when nobody says how long it is.
    pub length: f64,
    pub place: f64,
    /// When it was there, by the clock of the bar.
    pub since: f64,
    pub playing: bool,
    pub seeks: bool,
    pub next: bool,
    pub previous: bool,
}

impl Media {
    pub fn now(&self, now: f64) -> f64 {
        let at = self.place + if self.playing { now - self.since } else { 0.0 };
        if self.length > 0.0 { at.clamp(0.0, self.length) } else { at.max(0.0) }
    }
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Timer {
    pub whole: f64,
    /// Seconds: when it ends if it runs, how much is left if not.
    pub ends: f64,
    pub left: f64,
    pub runs: bool,
    pub rings: bool,
}

impl Timer {
    pub fn left(&self, now: f64) -> f64 {
        if self.runs { (self.ends - now).max(0.0) } else { self.left }
    }
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Files {
    pub count: usize,
    pub name: String,
}

/// A button of the person's own (touchbar.json).
#[derive(Clone, Debug, PartialEq)]
pub struct Own {
    pub face: Face,
    pub act: Act,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct World {
    pub now: f64,
    pub class: String,
    pub title: String,
    pub full: bool,
    /// A place for text has the keyboard, and somebody writes.
    pub writes: bool,
    pub tabs: Vec<String>,
    pub tab: usize,
    pub files: Option<Files>,
    pub media: Option<Media>,
    pub timer: Option<Timer>,
    /// The way to take a picture that is chosen, while its bar is open.
    pub capture: Option<String>,
    /// The screen is being recorded.
    pub records: bool,
    pub mission: bool,
    pub desktops: Vec<(i64, String)>,
    pub desktop: i64,
    pub light: f64,
    pub sound: f64,
    pub muted: bool,
    pub keys: f64,
    pub quiet: bool, // Do Not Disturb
    pub dark: bool,
    pub deaf: bool, // the microphone is off
    pub locked: bool,
    pub touch_id: String,
    pub dynio: String,
    pub fn_down: bool,
    pub command: bool,
    /// The way of the row when fn is not held: F1 to F12 first.
    pub keys_first: bool,
    pub page: Page,
    /// Filled when its page opens.
    pub emoji: Rc<Row>,
    pub own: Vec<Own>,
}

impl World {
    /// Something waits for an answer, or a key is held that shows another row: the bar is lit for it, and for as long as it lasts.
    pub fn asks(&self) -> bool {
        self.fn_down || self.command || self.mission || self.capture.is_some() || !self.dynio.is_empty() || !matches!(self.touch_id.as_str(), "" | "idle") || self.timer.as_ref().is_some_and(|t| t.rings)
    }
}

pub fn clock(seconds: f64) -> String {
    let s = seconds.max(0.0) as u64;
    if s >= 3600 { format!("{}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60) } else { format!("{}:{:02}", s / 60, s % 60) }
}

pub fn sound_sign(world: &World) -> &'static str {
    match world.sound {
        _ if world.muted => "volume-x",
        s if s <= 0.0 => "volume",
        s if s < 0.5 => "volume-1",
        _ => "volume-2",
    }
}

fn slide(level: Level, world: &World) -> Item {
    let (id, glyph, value) = match level {
        Level::Light => ("light", "sun", world.light),
        Level::Sound => ("sound", sound_sign(world), world.sound),
        Level::Keys => ("keys", "keylight", world.keys),
    };
    let act = if level == Level::Sound { Act::Mute } else { Act::None };
    let line = Kind::Line { value, head: String::new(), tail: format!("{}", (value * 100.0).round()), runs: false };
    Item { kind: line, wide: true, ..sign(&format!("line {id}"), glyph, act) }
}

fn song(media: &Media, now: f64) -> Item {
    let at = media.now(now);
    let line = Kind::Line {
        value: if media.length > 0.0 { at / media.length } else { 0.0 },
        head: clock(at),
        tail: if media.length > 0.0 { format!("-{}", clock((media.length - at).ceil())) } else { String::new() },
        runs: media.playing,
    };
    Item { kind: line, wide: true, ..words("line song", "", if media.seeks && media.length > 0.0 { Act::Seek } else { Act::None }) }
}

fn player(media: &Media, now: f64, scene: &mut Scene) {
    scene.left = vec![];
    if media.previous {
        scene.left.push(sign("song previous", "skip-back", Act::Media("Previous")));
    }
    scene.left.push(sign("song play", if media.playing { "pause" } else { "play" }, Act::Media("PlayPause")));
    if media.next {
        scene.left.push(sign("song next", "skip-forward", Act::Media("Next")));
    }
    let name = if media.artist.is_empty() { media.title.clone() } else { format!("{}  {}", media.title, media.artist) };
    scene.middle = vec![words("song name", &name, Act::None), song(media, now)];
}

fn pick(does: &'static str, cells: Vec<Face>, at: Option<usize>) -> Item {
    Item { kind: Kind::Pick { cells, at, does }, wide: true, ..item(&format!("pick {does}"), Face::default(), Act::Cell(does)) }
}
fn cell(words: &str) -> Face {
    Face { words: words.to_string(), ..Face::default() }
}

pub const CAPTURE: [(&str, &str); 3] = [("screen", "Screen"), ("window", "Window"), ("area", "Selection")];
pub const F1: u16 = 59;

pub fn compose(world: &World) -> Scene {
    let mut scene = Scene::default();
    let now = world.now;

    // The sensor is right of the bar.
    if !matches!(world.touch_id.as_str(), "" | "idle") {
        let (sign_name, text) = match world.touch_id.as_str() {
            "matched" => ("check", "Done"),
            "retry" => ("arrow-right", "Once more"),
            "failed" => ("x", "Use your password"),
            _ => ("arrow-right", "Touch ID"),
        };
        scene.strip = vec![words("touch id", text, Act::None).with(sign_name)];
        return scene;
    }
    // fn brings the other one.
    if if world.keys_first && !world.locked { !world.fn_down && world.page == Page::App } else { world.fn_down } {
        scene.middle = (0..12).map(|i| words(&format!("f{}", i + 1), &format!("F{}", i + 1), Act::Key(if i < 10 { F1 + i } else { 87 + i - 10 })).wide()).collect();
        return scene;
    }

    scene.strip = strip(world);
    if let Page::Slide(LevelPage(level)) = world.page {
        scene.right = vec![slide(level, world)];
        return scene;
    }
    if let Some(timer) = world.timer.as_ref().filter(|t| t.rings) {
        scene.middle = vec![words("timer name", "Time is up", Act::None).tone(Tone::Quiet).with("clock")];
        scene.right = vec![words("timer more", "1 more minute", Act::Timer("snooze")), words("timer stop", "Stop", Act::Timer("dismiss")).tone(Tone::Main)];
        let _ = timer;
        return scene;
    }
    // Nobody can see here what the locked Mac was doing.
    if world.locked {
        if let Some(media) = &world.media {
            player(media, now, &mut scene);
        }
        return scene;
    }
    match world.page {
        Page::More => {
            scene.left = vec![
                Item { name: "Lock", ..sign("lock", "lock", Act::Island("lock lock")) },
                Item { name: "Screenshot", ..sign("camera", "camera", Act::Island("capture bar")) },
                Item { name: "Do Not Disturb", ..sign("quiet", if world.quiet { "bell-off" } else { "bell" }, Act::Island("toggles dnd")).on(world.quiet) },
                Item { name: "Dark Mode", ..sign("dark", "moon", Act::Island("toggles darkmode")).on(world.dark) },
            ];
            scene.middle = vec![slide(Level::Light, world), slide(Level::Keys, world), slide(Level::Sound, world)];
            return scene;
        }
        Page::Emoji if !world.emoji.all.is_empty() => {
            scene.left = vec![sign("emoji close", "x", Act::Page(Page::App))];
            scene.middle = vec![Item { kind: Kind::Emoji(world.emoji.clone()), ..item("emoji row", Face::default(), Act::None) }.wide()];
            scene.right = vec![sign("emoji next", "chevron-right", Act::Cell("emoji next"))];
            return scene;
        }
        Page::Media if world.media.is_some() => {
            player(world.media.as_ref().unwrap(), now, &mut scene);
            return scene;
        }
        Page::Timer if world.timer.is_some() => {
            let timer = world.timer.as_ref().unwrap();
            let left = timer.left(now);
            scene.left = vec![sign("timer runs", if timer.runs { "pause" } else { "play" }, Act::Timer(if timer.runs { "pause" } else { "resume" }))];
            let line = Kind::Line { value: if timer.whole > 0.0 { 1.0 - left / timer.whole } else { 0.0 }, head: clock(left.ceil()), tail: String::new(), runs: timer.runs };
            scene.middle = vec![Item { kind: line, wide: true, ..words("line timer", "", Act::None) }];
            scene.right = vec![words("timer add", "+1 min", Act::Timer("add")), sign("timer end", "x", Act::Timer("clear"))];
            return scene;
        }
        _ => {}
    }

    if let Some(way) = &world.capture {
        let (kind, what) = way.split_once('-').unwrap_or(("photo", "area"));
        scene.left = vec![pick("kind", vec![Face { sign: "camera".into(), ..Face::default() }, Face { sign: "video".into(), ..Face::default() }], Some(usize::from(kind == "video")))];
        scene.middle = vec![pick("what", CAPTURE.iter().map(|(_, name)| cell(name)).collect(), CAPTURE.iter().position(|(id, _)| *id == what))];
        scene.right = vec![match kind {
            "video" if world.records => words("record stop", "Stop", Act::Island("capture stop")).tone(Tone::Red),
            "video" => words("take", "Record", Act::Island("capture take")).tone(Tone::Main),
            _ => words("take", "Take", Act::Island("capture take")).tone(Tone::Main),
        }];
        return scene;
    }
    if world.mission {
        let at = world.desktops.iter().position(|(id, _)| *id == world.desktop);
        scene.middle = vec![pick("desktop", world.desktops.iter().map(|(_, name)| cell(name)).collect(), at)];
        scene.right = vec![Item { name: "New desktop", ..sign("desktop new", "plus", Act::Cell("desktop new")) }];
    } else if !world.dynio.is_empty() {
        // Said until now, or said by Dynio: both end here.
        scene.middle = vec![words("dynio says", &world.dynio, Act::None).with("dynio")];
        scene.right = vec![words("dynio ends", if world.dynio == "Listening" { "Done" } else { "Stop" }, Act::Run("dynio stop".into()))];
    } else {
        apps::row(world, &mut scene);
        // A film that fills the screen, or music with nothing else to do.
        let empty = scene.left.is_empty() && scene.middle.is_empty() && scene.right.is_empty();
        if let Some(media) = world.media.as_ref().filter(|m| (world.full && m.playing) || empty) {
            scene.right.clear();
            player(media, now, &mut scene);
        }
    }
    chips(world, &mut scene);
    if world.command {
        named(&mut scene);
    }
    scene
}

/// What runs by itself and is not in the row already.
fn chips(world: &World, scene: &mut Scene) {
    if world.records {
        scene.chips.push(sign("chip record", "square", Act::Island("capture stop")).tone(Tone::Red));
    }
    if let Some(timer) = &world.timer {
        scene.chips.push(words("chip timer", &clock(timer.left(world.now).ceil()), Act::Page(Page::Timer)).with("clock").tone(if timer.runs { Tone::Plain } else { Tone::Quiet }));
    }
    let shown = scene.middle.iter().any(|i| i.id == "line song");
    if let Some(media) = world.media.as_ref().filter(|m| m.playing && !shown) {
        let _ = media;
        scene.chips.push(sign("chip song", "music", Act::Page(Page::Media)));
    }
}

/// The person's own places, and the way to everything else.
fn strip(world: &World) -> Vec<Item> {
    let open = match world.page {
        Page::Slide(LevelPage(level)) => Some(level),
        _ => None,
    };
    let mut all: Vec<Item> = if world.locked {
        vec![sign("light", "sun", Act::Slide(Level::Light)), sign("sound", sound_sign(world), Act::Slide(Level::Sound))]
    } else {
        world.own.iter().enumerate().map(|(i, own)| {
            let id = match &own.act {
                Act::Slide(Level::Light) => "light".to_string(),
                Act::Slide(Level::Sound) => "sound".to_string(),
                Act::Slide(Level::Keys) => "keys".to_string(),
                _ => format!("own {i} {}{}", own.face.sign, own.face.words),
            };
            let mut one = item(&id, own.face.clone(), own.act.clone());
            if own.act == Act::Slide(Level::Sound) {
                one.face.sign = sound_sign(world).to_string();
            }
            one
        }).collect()
    };
    for one in &mut all {
        if one.act == Act::Page(Page::Emoji) && world.page == Page::Emoji {
            (one.on, one.act) = (true, Act::Page(Page::App));
            continue;
        }
        one.on = matches!((&one.act, open), (Act::Slide(level), Some(o)) if *level == o);
    }
    if !world.locked {
        let more = world.page == Page::More;
        all.push(sign("more", if more { "x" } else { "sliders-horizontal" }, Act::Page(if more { Page::App } else { Page::More })));
    }
    all
}

/// "super+shift+z" as it stands on the keyboard: ⇧⌘Z.
pub fn chord_words(chord: &str) -> String {
    let (mut before, mut key) = ([false; 4], String::new());
    for part in chord.split('+') {
        match part {
            "ctrl" => before[0] = true,
            "alt" => before[1] = true,
            "shift" => before[2] = true,
            "super" => before[3] = true,
            "bracketleft" => key = "[".into(),
            "bracketright" => key = "]".into(),
            "backspace" => key = "⌫".into(),
            "return" => key = "↩".into(),
            "space" => key = "Space".into(),
            "grave" => key = "`".into(),
            "slash" => key = "/".into(),
            "equal" => key = "+".into(),
            "minus" => key = "−".into(),
            "left" => key = "←".into(),
            "right" => key = "→".into(),
            "up" => key = "↑".into(),
            "down" => key = "↓".into(),
            other => key = other.to_uppercase(),
        }
    }
    ["⌃", "⌥", "⇧", "⌘"].iter().zip(before).filter(|(_, on)| *on).map(|(s, _)| *s).collect::<String>() + &key
}

/// Command is held: the same buttons, by their names and with their shortcuts.
fn named(scene: &mut Scene) {
    let all: Vec<Item> = scene.left.drain(..).chain(scene.middle.drain(..)).chain(scene.right.drain(..)).filter_map(|i| {
        let Act::Press(chord) = &i.act else { return None };
        (!i.name.is_empty() && !chord.contains("ctrl")).then(|| Item { id: format!("name {}", i.id), face: Face { sign: String::new(), words: format!("{}  {}", chord_words(chord), i.name) }, wide: false, on: false, ..i.clone() })
    }).collect();
    scene.middle = all;
    scene.chips.clear();
}

pub fn tabs(names: &[String], at: usize) -> Item {
    pick("tab", names.iter().map(|n| cell(n)).collect(), Some(at))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_page_of_emoji_only_when_it_has_some_and_never_locked() {
        let own = vec![Own { face: Face { sign: "emoji".into(), ..Face::default() }, act: Act::Page(Page::Emoji) }];
        let full = World { page: Page::Emoji, emoji: Row { all: vec![(1, "😀")], starts: vec![0] }.into(), own, class: "firefox".into(), ..World::default() };
        let has = |w: &World| compose(w).middle.iter().any(|i| matches!(i.kind, Kind::Emoji(_)));
        assert!(has(&full));
        let s = compose(&full);
        assert_eq!((s.left[0].act.clone(), s.strip[0].on, s.strip[0].act.clone()), (Act::Page(Page::App), true, Act::Page(Page::App)), "both close it");
        assert!(!has(&World { emoji: Rc::default(), ..full.clone() }));
        assert!(!has(&World { locked: true, ..full.clone() }));
        let closed = compose(&World { page: Page::App, ..full });
        assert_eq!((closed.strip[0].on, closed.strip[0].act.clone()), (false, Act::Page(Page::Emoji)));
    }
}
