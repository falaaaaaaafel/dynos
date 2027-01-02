//! The Touch Bar of dynOS.
//!
//! It sleeps until something happens: a finger, fn or Command, a word of the compositor, of a player or of the island. Then it
//! works out the row (scene), lets it move there (stage) and sends the columns that changed to the panel, sixty times a second
//! as long as something moves and never otherwise.

mod apps;
mod bus;
mod device;
mod emoji;
mod hypr;
mod lay;
mod link;
mod motion;
mod paint;
mod parts;
mod scene;
mod sheet;
mod stage;
mod svg;
mod wish;

use std::{
    os::fd::RawFd,
    process::{Child, Command, Stdio},
    sync::atomic::{AtomicBool, Ordering},
    time::{Duration, Instant, SystemTime, UNIX_EPOCH},
};

use serde_json::{Value, json};

use bus::Bus;
use device::{Clicks, Digitizer, Events, Touch};
use hypr::Hypr;
use lay::{HEIGHT, width};
use link::{Door, Line};
use motion::Spring;
use paint::{Frame, Signs};
use parts::Hands;
use scene::{Act, Files, Kind, Level, LevelPage, Page, Scene, Timer, World, compose};
use stage::{Deed, Stage};
use wish::{Lamp, Wish};

const FRAME: f64 = 1.0 / 60.0;
/// A line that opened from the strip goes again after so long, another page after the second.
const SLIDE_STAYS: f64 = 2.5;
const PAGE_STAYS: f64 = 12.0;
/// Who writes looks for the next one a while later.
const EMOJI_STAYS: f64 = 60.0;
/// It is dim for the last part of its time and then dark: a touch now keeps it.
const DIM: f64 = 0.2;
/// Nobody was there when nothing was typed, touched or moved for so many seconds: who comes back finds the bar lit.
const AWAY: u32 = 60;
/// How light the letters are, to the eye, when the keys have no light at all: they can still be read.
const LEAST: f64 = 0.34;
/// The light follows as quickly as a piece of the bar of this size would.
const LIGHT: f64 = 480.0;
/// Command has to be held: a quick shortcut changes nothing.
const HOLD: f64 = 0.55;
/// The lamps get a new value at most so often, the sound (a program each time) more seldom.
const LAMP_PAUSE: f64 = 0.03;
const SOUND_PAUSE: f64 = 0.05;
/// What the island says of a value is late while a finger still changes it.
const ECHO: f64 = 0.8;

static STOP: AtomicBool = AtomicBool::new(false);
extern "C" fn stop(_: i32) {
    STOP.store(true, Ordering::Relaxed);
}

#[derive(Clone, Copy, Debug, PartialEq)]
enum Awake {
    Lit,
    Dim,
    Dark,
}

/// The panel with its lamp and keys, or a folder that takes their place in the tests.
enum Out {
    Mac { panel: device::Panel, lamp: device::Lamp, keys: Hands, clicks: Clicks },
    Folder { place: std::path::PathBuf, log: std::fs::File },
}

impl Out {
    fn note(log: &mut std::fs::File, text: String) {
        use std::io::Write;
        let _ = writeln!(log, "{text}");
    }
    fn send(&mut self, frame: &Frame, left: usize, right: usize, light: f32) -> device::Result<()> {
        match self {
            Out::Mac { panel, .. } => panel.send(&frame.pixels, left, right, light),
            Out::Folder { place, log } => {
                Self::note(log, format!("frame {left} {right} {light:.2}"));
                let bytes: Vec<u8> = frame.pixels.iter().flat_map(|p| p.to_le_bytes()).collect();
                Ok(std::fs::write(place.join("frame"), bytes)?)
            }
        }
    }
    fn lamp(&mut self, value: u32) -> device::Result<()> {
        match self {
            Out::Mac { lamp, .. } => lamp.set(value),
            Out::Folder { log, .. } => {
                Self::note(log, format!("lamp {value}"));
                Ok(())
            }
        }
    }
    fn key(&mut self, key: u16, down: bool) {
        match self {
            Out::Mac { keys, .. } => keys.key(key, down),
            Out::Folder { log, .. } => Self::note(log, format!("key {key} {}", u8::from(down))),
        }
    }
    fn clicks(&mut self) -> Option<&mut Clicks> {
        if let Out::Mac { clicks, .. } = self { Some(clicks) } else { None }
    }
}

struct Bar {
    started: Instant,
    wish: Wish,
    world: World,
    scene: Scene,
    stage: Stage,
    signs: Signs,
    frame: Frame,
    shown: Vec<u32>,
    out: Out,
    awake: Awake,
    /// The touch that lit it up does nothing else.
    only_woke: bool,
    /// When it dims, goes dark; when a page goes; when Command counts as held; when the next frame, second is due.
    dims: Option<f64>,
    darkens: Option<f64>,
    page_ends: Option<f64>,
    command_since: Option<f64>,
    drawn: f64,
    dirty: bool,
    address: String,
    hypr: Option<Hypr>,
    session: Option<Bus>,
    system: Option<Bus>,
    island: Option<Line>,
    tabs: Option<Line>,
    /// Which app of ours said that files are selected.
    chosen: Option<String>,
    screen_lamp: Option<(String, u32)>,
    key_lamp: Option<(String, u32)>,
    waiting: [Option<f64>; 3],
    sent: [f64; 3],
    set: [f64; 3],
    sounding: Option<Child>,
    /// Emoji that still have to be typed, and who is typing. One after the other, or they would come in any order.
    to_type: String,
    typing: Option<Child>,
    glow: Glow,
    /// Something asks for an answer.
    wanted: bool,
}

fn slot(level: Level) -> usize {
    match level {
        Level::Light => 0,
        Level::Sound => 1,
        Level::Keys => 2,
    }
}

/// CIE 1976, as /usr/local/lib/dynos/keylight has it: what the eye sees of a lamp, and back.
fn seen(power: f64) -> f64 {
    if power > 8.0 / 903.3 { (116.0 * power.cbrt() - 16.0) / 100.0 } else { 9.033 * power }
}
fn power(seen: f64) -> f64 {
    let l = seen * 100.0;
    if l > 8.0 { ((l + 16.0) / 116.0).powi(3) } else { l / 903.3 }
}

/// How light the letters are to the eye beside keys whose lamps have this part of their power: every step of the keys is a step here.
fn beside(keys: f64) -> f64 {
    LEAST + (1.0 - LEAST) * seen(keys.clamp(0.0, 1.0))
}

/// The light of the letters on its way to where it belongs, and what the panel had last.
struct Glow {
    way: Spring,
    had: f32,
}

impl Glow {
    fn new() -> Self {
        Self { way: Spring::at(1.0, LIGHT, 0.002), had: 1.0 }
    }
    /// What the colours are multiplied with.
    fn light(&self, now: f64) -> f32 {
        power(self.way.value(now)).powf(1.0 / 2.2) as f32
    }
    /// The next picture is another one. At the very moment of a new goal the light is still what it was: only the way tells.
    fn moves(&self, now: f64) -> bool {
        !self.way.still(now) || self.light(now) != self.had
    }
}

fn start(program: &str, words: &[&str]) {
    // Its parent is gone at once, so nobody has to wait for it.
    if let Ok(mut child) = Command::new("systemd-run").args(["--user", "--quiet", "--collect", "--", program]).args(words).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).spawn() {
        let _ = child.wait();
    }
}

impl Bar {
    fn now(&self) -> f64 {
        self.started.elapsed().as_secs_f64()
    }

    // ---- what is known ----

    fn ask_compositor(&mut self) {
        let Some(hypr) = &self.hypr else { return };
        if let Some(w) = hypr.json("activewindow") {
            self.world.class = w["class"].as_str().unwrap_or("").into();
            self.world.title = w["title"].as_str().unwrap_or("").into();
            self.world.full = w["fullscreen"].as_i64().unwrap_or(0) > 0;
            self.address = w["address"].as_str().unwrap_or("").trim_start_matches("0x").into();
        }
        if let Some(d) = hypr.json("activeworkspace") {
            self.world.desktop = d["id"].as_i64().unwrap_or(1);
        }
    }

    /// The desktops with the app that was used last on each, asked only while Mission Control is open.
    fn ask_desktops(&mut self) {
        let Some(hypr) = &self.hypr else { return };
        let mut ids: Vec<i64> = hypr.json("workspaces").and_then(|all| Some(all.as_array()?.iter().filter_map(|w| w["id"].as_i64()).filter(|id| *id > 0).collect())).unwrap_or_default();
        if !ids.contains(&self.world.desktop) {
            ids.push(self.world.desktop);
        }
        ids.sort_unstable();
        let windows = hypr.json("clients").unwrap_or(Value::Null);
        let last = |id: i64| windows.as_array()?.iter().filter(|w| w["workspace"]["id"].as_i64() == Some(id) && w["mapped"] == true).min_by_key(|w| w["focusHistoryID"].as_i64()).map(|w| apps::name(w["class"].as_str().unwrap_or("")));
        self.world.desktops = ids.iter().enumerate().map(|(i, id)| (*id, last(*id).unwrap_or_else(|| format!("Desktop {}", i + 1)))).collect();
    }

    fn compositor(&mut self) -> device::Result<()> {
        let Some(all) = self.hypr.as_mut().map(Hypr::read) else { return Ok(()) };
        for said in all.ok_or("the compositor is gone")? {
            match said {
                hypr::Said::Window { class, title } => {
                    if class != self.world.class {
                        self.world.writes = false;
                        self.world.page = Page::App;
                    }
                    (self.world.class, self.world.title) = (class, title);
                }
                hypr::Said::Address(address) => self.address = address,
                hypr::Said::Title { address, title } if address == self.address => self.world.title = title,
                hypr::Said::Title { .. } => {}
                hypr::Said::Full(full) => self.world.full = full,
                hypr::Said::Writes(writes) => self.world.writes = writes,
                hypr::Said::Desktop(id) => {
                    self.world.desktop = id;
                    if self.world.mission {
                        self.ask_desktops();
                    }
                }
                hypr::Said::Desktops if self.world.mission => self.ask_desktops(),
                hypr::Said::Desktops => {}
                hypr::Said::Layer { name, open } => {
                    if name == "dynos-mission" {
                        self.world.mission = open;
                        if open {
                            self.ask_desktops();
                        }
                    }
                    // The island is there again.
                    if open && self.island.is_none() && (name.starts_with("dynoshell") || name == "quickshell") {
                        self.meet_island();
                    }
                }
            }
        }
        Ok(())
    }

    fn meet_island(&mut self) {
        self.island = Line::island();
        self.tell_island(json!({ "idle": if self.wish.lit > 0.0 { AWAY } else { 0 } }));
    }
    fn tell_island(&mut self, what: Value) {
        if let Some(line) = &mut self.island {
            line.say(&what);
        }
    }

    fn island(&mut self) {
        let Some(line) = &mut self.island else { return };
        let Some(all) = line.read() else {
            self.island = None;
            self.world.capture = None;
            self.world.timer = None;
            self.stir();
            return;
        };
        let now = self.now();
        for said in all {
            let number = |name: &str| said[name].as_f64();
            for (level, name) in [(Level::Light, "light"), (Level::Sound, "sound")] {
                if let Some(v) = number(name).filter(|_| now - self.set[slot(level)] > ECHO) {
                    *self.value(level) = v.clamp(0.0, 1.0);
                }
            }
            let w = &mut self.world;
            for (flag, name) in [(&mut w.muted, "muted"), (&mut w.quiet, "quiet"), (&mut w.dark, "dark"), (&mut w.locked, "locked"), (&mut w.records, "records")] {
                if let Some(on) = said[name].as_bool() {
                    *flag = on;
                }
            }
            if let Some(way) = said.get("capture") {
                w.capture = way.as_str().filter(|s| !s.is_empty()).map(str::to_string);
            }
            if let Some(says) = said.get("dynio") {
                w.dynio = match says.as_str() {
                    Some("listening") => "Listening",
                    Some("thinking") => "Thinking",
                    Some("speaking") => "Speaking",
                    _ => "",
                }.into();
            }
            if let Some(t) = said.get("timer") {
                let clock = SystemTime::now().duration_since(UNIX_EPOCH).map_or(0.0, |d| d.as_secs_f64());
                w.timer = t["whole"].as_f64().map(|whole| Timer {
                    whole: whole / 1000.0,
                    ends: now + t["ends"].as_f64().unwrap_or(0.0) / 1000.0 - clock,
                    left: t["left"].as_f64().unwrap_or(0.0) / 1000.0,
                    runs: t["runs"] == true,
                    rings: t["rings"] == true,
                });
            }
            if let Some(c) = said["accent"].as_str().and_then(|c| u32::from_str_radix(c.trim_start_matches('#'), 16).ok()) {
                self.stage.set_accent([(c >> 16) as u8, (c >> 8) as u8, c as u8]);
                self.dirty = true;
            }
            // Somebody came back. That they work without the bar does not light it, nor keep it lit.
            if said["away"] == false {
                self.stir();
            }
        }
    }

    fn browser(&mut self) {
        let Some(line) = &mut self.tabs else { return };
        match line.read() {
            None => {
                self.tabs = None;
                self.world.tabs.clear();
            }
            Some(all) => {
                for said in all {
                    self.world.tabs = said["tabs"].as_array().map(|t| t.iter().filter_map(|n| n.as_str()).map(str::to_string).collect()).unwrap_or_default();
                    self.world.tab = said["at"].as_u64().unwrap_or(0) as usize;
                }
            }
        }
    }

    fn session(&mut self) {
        let now = self.now();
        let Some(all) = self.session.as_mut().map(|b| b.read(now)) else { return };
        let Some(all) = all else {
            self.session = None;
            return;
        };
        for said in all {
            match said {
                bus::Said::Media => self.world.media = self.session.as_ref().and_then(Bus::media),
                bus::Said::Chosen(who, what) => {
                    let said: Value = serde_json::from_str(&what).unwrap_or(Value::Null);
                    let count = said["count"].as_u64().unwrap_or(0) as usize;
                    // Of two windows only the one in front may take its own word back.
                    if count > 0 || self.chosen.as_ref().is_none_or(|c| *c == who) {
                        self.world.files = (count > 0).then(|| Files { count, name: said["name"].as_str().unwrap_or("").into() });
                        self.chosen = (count > 0).then_some(who);
                    }
                }
                _ => {}
            }
        }
    }

    fn system(&mut self) {
        let now = self.now();
        let Some(all) = self.system.as_mut().map(|b| b.read(now)) else { return };
        let Some(all) = all else {
            self.system = None;
            return;
        };
        for said in all {
            match said {
                bus::Said::TouchId(state) => {
                    self.world.touch_id = state;
                    self.stir();
                }
                bus::Said::KeyLight => self.look_at_keys(),
                _ => {}
            }
        }
    }

    fn look_at_keys(&mut self) {
        let Some((name, most)) = &self.key_lamp else { return };
        let Some(now) = device::number("leds", name, "brightness") else { return };
        let part = f64::from(now) / f64::from(*most);
        if self.now() - self.set[2] > ECHO {
            self.world.keys = seen(part);
        }
        let now = self.now();
        self.glow.way.to(if self.wish.lamp == Lamp::Keys { beside(part) } else { 1.0 }, now);
    }
    fn moves(&self, now: f64) -> bool {
        self.awake != Awake::Dark && (!self.stage.still(now) || self.glow.moves(now))
    }

    fn look_at_levels(&mut self) {
        if let Some((name, most)) = &self.screen_lamp
            && let Some(now) = device::number("backlight", name, "brightness")
        {
            self.world.light = f64::from(now) / f64::from(*most);
        }
        self.look_at_keys();
        // The island says the sound; without it wpctl does.
        if self.island.is_none()
            && let Ok(out) = Command::new("wpctl").args(["get-volume", "@DEFAULT_AUDIO_SINK@"]).stderr(Stdio::null()).output()
        {
            let text = String::from_utf8_lossy(&out.stdout).into_owned();
            if let Some(v) = text.split_whitespace().nth(1).and_then(|v| v.parse::<f64>().ok()) {
                (self.world.sound, self.world.muted) = (v.min(1.0), text.contains("MUTED"));
            }
        }
    }

    fn value(&mut self, level: Level) -> &mut f64 {
        match level {
            Level::Light => &mut self.world.light,
            Level::Sound => &mut self.world.sound,
            Level::Keys => &mut self.world.keys,
        }
    }

    // ---- light and dark ----

    /// Somebody is there.
    fn stir(&mut self) {
        let now = self.now();
        self.darkens = None;
        self.dims = (self.wish.lit > 0.0).then_some(now + self.wish.lit * (1.0 - DIM));
        if self.awake == Awake::Dark {
            self.look_at_levels();
            self.glow.way.put(self.glow.way.goal);
            self.world.now = now;
            self.scene = compose(&self.world);
            self.stage.show(&self.scene, now, &mut self.signs);
            self.stage.settle();
        }
        if self.awake != Awake::Lit {
            self.awake = Awake::Lit;
            self.dirty = true;
        }
    }
    /// The bar was not used for most of its time.
    fn leave(&mut self, now: f64) {
        self.dims = None;
        if self.awake != Awake::Lit || self.wish.lit <= 0.0 {
            return;
        }
        if self.wanted || self.stage.touched() {
            self.dims = Some(now + self.wish.lit * (1.0 - DIM));
            return;
        }
        self.awake = Awake::Dim;
        self.dirty = true;
        self.darkens = Some(now + self.wish.lit * DIM);
    }
    /// What asks for an answer lights the bar when it begins, and keeps it lit.
    fn heed(&mut self) {
        let wanted = self.world.asks();
        if wanted && !self.wanted {
            self.stir();
        }
        self.wanted = wanted;
    }

    // ---- what is done ----

    fn deeds(&mut self, all: Vec<Deed>) {
        for one in all {
            match one {
                Deed::Down(key) => self.out.key(key, true),
                Deed::Up(key) => self.out.key(key, false),
                Deed::Do(act) => self.act(act),
                Deed::Set(level, value) => {
                    let value = if level == Level::Light { value.max(0.05) } else { value };
                    *self.value(level) = value;
                    if level == Level::Sound && value > 0.0 && self.world.muted {
                        self.world.muted = false;
                    }
                    self.waiting[slot(level)] = Some(value);
                    self.set[slot(level)] = self.now();
                    self.flush();
                }
                Deed::Seek(to) => {
                    let now = self.now();
                    if let Some(bus) = &mut self.session {
                        bus.seek(to, now);
                        self.world.media = bus.media();
                    }
                }
                Deed::Cell(does, at) => self.cell(does, at),
                Deed::Click | Deed::Release | Deed::Stop => {
                    if self.wish.click
                        && let Some(clicks) = self.out.clicks()
                    {
                        match one {
                            Deed::Click => clicks.press(),
                            Deed::Release => clicks.release(),
                            _ => clicks.stop(),
                        }
                    }
                }
            }
        }
    }

    fn act(&mut self, act: Act) {
        match act {
            Act::Press(chord) => {
                if let Some(h) = &self.hypr {
                    h.press(&chord);
                }
            }
            Act::Desk(name) => {
                if let Some(h) = &self.hypr {
                    h.desk(name);
                }
            }
            Act::Island(words) => self.ask_island(words),
            Act::Run(command) => start("sh", &["-c", &command]),
            Act::Media(what) => {
                if let Some(b) = &self.session {
                    b.play(what);
                }
            }
            Act::Timer(what) => self.tell_island(json!({ "timer": what })),
            Act::Slide(level) => {
                self.world.page = Page::Slide(LevelPage(level));
                self.look_at_levels();
                self.refresh();
                let now = self.now();
                self.stage.take(level, now, &mut self.signs);
            }
            Act::Mute => {
                self.world.muted = !self.world.muted;
                let _ = Command::new("wpctl").args(["set-mute", "@DEFAULT_AUDIO_SINK@", if self.world.muted { "1" } else { "0" }]).spawn().map(|mut c| c.wait());
            }
            Act::Page(page) => {
                if page == Page::More {
                    self.look_at_levels();
                }
                if page == Page::Emoji {
                    self.world.emoji = self.signs.pictures().map(|p| p.row(&emoji::recent(&emoji::file()))).unwrap_or_default().into();
                    if self.world.emoji.all.is_empty() {
                        return self.act(Act::Desk("emoji"));
                    }
                }
                self.world.page = page;
            }
            Act::Cell("desktop new") => self.cell("desktop new", 0),
            Act::Cell("emoji next") => self.stage.next_group(self.now()),
            Act::None | Act::Key(_) | Act::Cell(_) | Act::Seek => {}
        }
    }

    fn ask_island(&mut self, words: &'static str) {
        if self.island.is_some() {
            return self.tell_island(json!({ "do": words }));
        }
        let mut all = vec!["-c", "dynoshell", "ipc", "call"];
        all.extend(words.split(' '));
        start("qs", &all);
    }

    fn cell(&mut self, does: &str, at: usize) {
        match does {
            "tab" => {
                self.world.tab = at;
                if let Some(line) = &mut self.tabs {
                    line.say(&json!({ "tab": at }));
                }
            }
            // The row stays as it is: what was used last stands in front when it is opened again.
            "emoji" => {
                if let Some((_, one)) = self.world.emoji.all.get(at).filter(|_| !self.world.locked) {
                    if let Err(e) = emoji::used(&emoji::file(), one) {
                        eprintln!("dynos-touchbar: the last emoji: {e}");
                    }
                    self.to_type.push_str(one);
                    self.type_on();
                }
            }
            "desktop" => {
                if let (Some(h), Some((id, _))) = (&self.hypr, self.world.desktops.get(at)) {
                    self.world.desktop = *id;
                    h.go(&id.to_string());
                }
            }
            "desktop new" => {
                if let Some(h) = &self.hypr {
                    h.go(&(self.world.desktops.iter().map(|(id, _)| *id).max().unwrap_or(0) + 1).to_string());
                }
            }
            "kind" | "what" => {
                let now = self.world.capture.clone().unwrap_or_default();
                let (kind, what) = now.split_once('-').unwrap_or(("photo", "area"));
                let way = if does == "kind" { format!("{}-{what}", ["photo", "video"][at.min(1)]) } else { format!("{kind}-{}", scene::CAPTURE[at.min(2)].0) };
                self.world.capture = Some(way.clone());
                self.tell_island(json!({ "capture": way }));
            }
            _ => {}
        }
    }

    /// As Dynio types: the clipboard is left alone.
    fn type_on(&mut self) {
        if self.typing.as_mut().is_some_and(|c| !matches!(c.try_wait(), Ok(None))) {
            self.typing = None;
        }
        if self.world.locked {
            self.to_type.clear();
        }
        if self.typing.is_none() && !self.to_type.is_empty() {
            let text = std::mem::take(&mut self.to_type);
            self.typing = Command::new("systemd-run").args(["--user", "--quiet", "--collect", "--wait", "--", "wtype", "--", &text]).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).spawn().ok();
        }
    }

    /// The newest value goes out, the ones between are left out.
    fn flush(&mut self) {
        let now = self.now();
        if self.sounding.as_mut().is_some_and(|c| !matches!(c.try_wait(), Ok(None))) {
            self.sounding = None;
        }
        for level in [Level::Light, Level::Sound, Level::Keys] {
            let i = slot(level);
            let pause = if level == Level::Sound { SOUND_PAUSE } else { LAMP_PAUSE };
            if self.waiting[i].is_none() || now - self.sent[i] < pause || (level == Level::Sound && self.sounding.is_some()) {
                continue;
            }
            let value = self.waiting[i].take().unwrap_or(0.0);
            self.sent[i] = now;
            match level {
                Level::Sound => {
                    let say = format!("wpctl set-volume -l 1 @DEFAULT_AUDIO_SINK@ {value:.3}{}", if value > 0.0 { "; wpctl set-mute @DEFAULT_AUDIO_SINK@ 0" } else { "" });
                    self.sounding = Command::new("sh").args(["-c", &say]).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).spawn().ok();
                }
                Level::Light => {
                    if let (Some(bus), Some((name, most))) = (&self.system, &self.screen_lamp) {
                        bus.lamp("backlight", name, (value * f64::from(*most)).round() as u32);
                    }
                }
                Level::Keys => {
                    if let (Some(bus), Some((name, most))) = (&self.system, &self.key_lamp) {
                        bus.lamp("leds", name, (power(value) * f64::from(*most)).round() as u32);
                    }
                }
            }
        }
    }

    // ---- the picture ----

    fn refresh(&mut self) {
        if self.awake == Awake::Dark {
            return;
        }
        self.world.now = self.now();
        let scene = compose(&self.world);
        if scene != self.scene {
            self.scene = scene;
            self.forget_emoji();
            self.stage.show(&self.scene, self.world.now, &mut self.signs);
            self.dirty = true;
        }
    }

    /// Their page is closed: the list goes. The pictures go when the last of them is out of sight (present).
    fn forget_emoji(&mut self) {
        if self.world.page != Page::Emoji && !self.world.emoji.all.is_empty() {
            self.world.emoji = Default::default();
        }
    }

    /// The columns between which the picture is another one.
    fn changed(&self) -> Option<(usize, usize)> {
        let width = self.frame.width;
        let (mut left, mut right) = (width, 0);
        for (new, old) in self.frame.pixels.chunks_exact(width).zip(self.shown.chunks_exact(width)) {
            if new == old {
                continue;
            }
            left = left.min(new.iter().zip(old).position(|(a, b)| a != b).unwrap_or(width));
            right = right.max(new.iter().zip(old).rposition(|(a, b)| a != b).map_or(0, |i| i + 1));
        }
        (left < right).then_some((left, right))
    }

    fn present(&mut self) -> device::Result<()> {
        let now = self.now();
        if self.awake == Awake::Dark {
            self.frame.clear();
        } else {
            self.stage.draw(&mut self.frame, now, &mut self.signs);
        }
        if self.awake == Awake::Dark || !self.stage.shows_emoji() {
            self.signs.forget_pictures();
        }
        let light = self.glow.light(now);
        if light != self.glow.had && self.awake != Awake::Dark {
            self.shown.fill(1);
            self.glow.had = light;
        }
        if let Some((left, right)) = self.changed() {
            self.out.send(&self.frame, left, right, self.glow.had)?;
            self.shown.copy_from_slice(&self.frame.pixels);
        }
        self.out.lamp(match self.awake {
            Awake::Dark => 0,
            Awake::Dim => 1,
            Awake::Lit => if self.wish.lamp == Lamp::Dim { 1 } else { 2 },
        })?;
        (self.drawn, self.dirty) = (now, false);
        Ok(())
    }

    /// Does the row show a time that goes on by itself?
    fn counts(&self) -> bool {
        self.awake != Awake::Dark
            && (self.scene.middle.iter().any(|i| matches!(i.kind, Kind::Line { runs: true, .. })) || (self.scene.chips.iter().any(|i| i.id == "chip timer") && self.world.timer.as_ref().is_some_and(|t| t.runs)))
    }

    /// The next full second of what counts.
    fn next_second(&self) -> f64 {
        let now = self.now();
        let of = |at: f64| 1.0 - at.rem_euclid(1.0) + 0.004;
        let song = self.world.media.as_ref().filter(|m| m.playing).map(|m| of(m.now(now)));
        let timer = self.world.timer.as_ref().filter(|t| t.runs).map(|t| 1.004 - of(t.left(now)) + 0.004);
        now + song.into_iter().chain(timer).fold(1.0, f64::min).max(0.02)
    }

    // ---- fingers and keys ----

    fn touch(&mut self, touch: Touch) {
        let now = self.now();
        let was = self.awake;
        self.stir();
        if was == Awake::Dark
            && let Touch::Down(_, x) = touch
            && x * width() > lay::EDGE + lay::ESC
        {
            self.only_woke = true;
        }
        if self.only_woke {
            match touch {
                Touch::Up(finger) => {
                    self.stage.up(finger, now, &mut self.signs);
                }
                Touch::Down(..) | Touch::Move(..) => {}
            }
            self.only_woke = !matches!(touch, Touch::Up(_));
            return;
        }
        let deeds = match touch {
            Touch::Down(finger, x) => self.stage.down(finger, x * width(), now, &mut self.signs),
            Touch::Move(finger, x) => self.stage.moved(finger, x * width(), now),
            Touch::Up(finger) => self.stage.up(finger, now, &mut self.signs),
        };
        self.deeds(deeds);
        self.dirty = true;
        self.page_ends = match self.world.page {
            Page::App => None,
            Page::Slide(_) => Some(now + SLIDE_STAYS),
            Page::Emoji => Some(now + EMOJI_STAYS),
            _ => Some(now + PAGE_STAYS),
        };
    }

    fn modifier(&mut self, code: u16, down: bool) {
        if code == device::FN {
            self.world.fn_down = down;
            self.stir();
        } else {
            self.command_since = down.then(|| self.now());
            self.world.command = false;
        }
    }

    // ---- time ----

    fn tick(&mut self) {
        let now = self.now();
        let due = |at: Option<f64>| at.is_some_and(|t| now >= t);
        if due(self.dims) {
            self.leave(now);
        }
        if due(self.darkens) {
            self.darkens = None;
            self.awake = Awake::Dark;
            let deeds = self.stage.drop_fingers(now);
            self.deeds(deeds);
            self.world.page = Page::App;
            self.page_ends = None;
            self.dirty = true;
        }
        if due(self.page_ends) {
            self.page_ends = None;
            if self.stage.touched() {
                self.page_ends = Some(now + SLIDE_STAYS);
            } else {
                self.world.page = Page::App;
            }
        }
        if due(self.command_since.map(|t| t + HOLD)) {
            self.command_since = None;
            self.world.command = true;
        }
        if self.waiting.iter().any(Option::is_some) || self.sounding.is_some() {
            self.flush();
        }
        if self.typing.is_some() {
            self.type_on();
        }
    }

    fn wait(&self) -> i32 {
        let now = self.now();
        let mut next = f64::INFINITY;
        for at in [self.dims, self.darkens, self.page_ends, self.command_since.map(|t| t + HOLD)].into_iter().flatten() {
            next = next.min(at);
        }
        if (self.awake != Awake::Dark && self.dirty) || self.moves(now) {
            next = next.min(self.drawn + FRAME);
        }
        if self.awake != Awake::Dark && self.counts() {
            next = next.min(self.next_second());
        }
        if self.waiting.iter().any(Option::is_some) || self.sounding.is_some() || self.typing.is_some() {
            next = next.min(now + 0.012);
        }
        if next.is_infinite() { -1 } else { ((next - now) * 1000.0).ceil().clamp(0.0, 3.6e6) as i32 }
    }
}

/// Tells when a file in the folder of the settings is written.
fn watch_wishes() -> RawFd {
    let folder = wish::folder();
    let _ = std::fs::create_dir_all(&folder);
    let Ok(path) = std::ffi::CString::new(folder.as_os_str().as_encoded_bytes()) else { return -1 };
    // SAFETY: plain calls with a valid path; the descriptor lives as long as the program.
    unsafe {
        let fd = libc::inotify_init1(libc::IN_NONBLOCK | libc::IN_CLOEXEC);
        if fd >= 0 && libc::inotify_add_watch(fd, path.as_ptr(), libc::IN_CLOSE_WRITE | libc::IN_MOVED_TO) < 0 {
            return -1;
        }
        fd
    }
}
fn read_wish() -> Wish {
    Wish::read(&std::fs::read_to_string(wish::folder().join("touchbar.json")).unwrap_or_default())
}

fn open() -> device::Result<(Out, Digitizer, Option<Events>)> {
    if let Some(place) = std::env::var_os("DYNOS_BAR_TEST").map(std::path::PathBuf::from) {
        let log = std::fs::File::create(place.join("log"))?;
        return Ok((Out::Folder { log, place: place.clone() }, device::pretend_digitizer(&place.join("touch"))?, Some(device::pretend(&place.join("keys"))?)));
    }
    let parts = parts::take()?;
    let panel = device::Panel::new(parts.card)?;
    lay::is_wide(panel.width);
    let out = Out::Mac { panel, lamp: device::Lamp::new(parts.lamp), keys: parts.keys, clicks: Clicks::new(parts.clicks) };
    Ok((out, device::digitizer(parts.touch)?, parts.modifiers))
}

fn run() -> device::Result<()> {
    // The bar has just come from its driver, and the login hands its files over a moment later.
    let began = Instant::now();
    let (out, mut digitizer, mut modifiers) = loop {
        match open() {
            Err(_) if began.elapsed() < Duration::from_secs(4) => std::thread::sleep(Duration::from_millis(100)),
            all => break all?,
        }
    };
    // SAFETY: the handler only sets a flag.
    unsafe {
        libc::signal(libc::SIGINT, stop as *const () as libc::sighandler_t);
        libc::signal(libc::SIGTERM, stop as *const () as libc::sighandler_t);
        libc::signal(libc::SIGPIPE, libc::SIG_IGN);
    }
    let wish = read_wish();
    let wishes = watch_wishes();
    let door = Door::open();
    let mut bar = Bar {
        started: Instant::now(),
        world: World { own: wish.strip.clone(), keys_first: wish.keys_first, light: 0.5, sound: 0.5, desktop: 1, ..World::default() },
        wish, scene: Scene::default(), stage: Stage::new(), signs: Signs::new().ok_or("no font")?,
        frame: Frame::new(width() as usize, HEIGHT as usize), shown: vec![1; width() as usize * HEIGHT as usize],
        out, awake: Awake::Dark, only_woke: false, dims: None, darkens: None, page_ends: None, command_since: None, drawn: -1.0, dirty: true,
        address: String::new(), hypr: Hypr::open(), session: Bus::session(), system: Bus::system(), island: None, tabs: None, chosen: None,
        screen_lamp: device::screen_lamp(), key_lamp: device::key_lamp(), waiting: [None; 3], sent: [-1.0; 3], set: [-9.0; 3], sounding: None, to_type: String::new(), typing: None, glow: Glow::new(), wanted: false,
    };
    bar.ask_compositor();
    bar.meet_island();
    bar.stir();

    while !STOP.load(Ordering::Relaxed) {
        let of = |fd: Option<RawFd>| libc::pollfd { fd: fd.unwrap_or(-1), events: libc::POLLIN, revents: 0 };
        let mut all = [
            of(Some(digitizer.events.fd())), of(modifiers.as_ref().map(Events::fd)), of(bar.hypr.as_ref().map(Hypr::fd)), of(bar.session.as_ref().map(Bus::fd)),
            of(bar.system.as_ref().map(Bus::fd)), of(bar.island.as_ref().map(Line::fd)), of(door.as_ref().map(Door::fd)), of(bar.tabs.as_ref().map(Line::fd)), of(Some(wishes)),
        ];
        // SAFETY: the array lives through the call.
        let said = unsafe { libc::poll(all.as_mut_ptr(), all.len() as _, bar.wait()) };
        if said < 0 && std::io::Error::last_os_error().kind() != std::io::ErrorKind::Interrupted {
            return Err(std::io::Error::last_os_error().into());
        }
        let came = |i: usize| all[i].revents != 0;
        if came(0) {
            let raw = digitizer.events.read()?;
            for touch in digitizer.fingers.read(&raw) {
                bar.touch(touch);
                bar.refresh();
            }
        }
        if came(1) && let Some(events) = &mut modifiers {
            for e in events.read()?.iter().filter(|e| e.kind == 1 && e.value != 2 && (e.code == device::FN || device::COMMAND.contains(&e.code))) {
                bar.modifier(e.code, e.value == 1);
            }
        }
        if came(2) {
            bar.compositor()?;
        }
        if came(3) {
            bar.session();
        }
        if came(4) {
            bar.system();
        }
        if came(5) {
            bar.island();
        }
        if came(6) {
            bar.tabs = door.as_ref().and_then(Door::who).or(bar.tabs.take());
        }
        if came(7) {
            bar.browser();
        }
        if came(8) {
            let mut rest = [0u8; 4096];
            // SAFETY: reads what waits, up to the size of the buffer.
            while unsafe { libc::read(wishes, rest.as_mut_ptr().cast(), rest.len()) } > 0 {}
            let new = read_wish();
            if new != bar.wish {
                (bar.world.own, bar.world.keys_first) = (new.strip.clone(), new.keys_first);
                bar.wish = new;
                bar.look_at_keys();
                bar.tell_island(json!({ "idle": if bar.wish.lit > 0.0 { AWAY } else { 0 } }));
                bar.stir();
                bar.dirty = true;
            }
        }
        bar.tick();
        bar.heed();
        bar.refresh();
        let now = bar.now();
        if (bar.dirty || bar.moves(now)) && now - bar.drawn >= FRAME * 0.9 {
            bar.present()?;
        }
    }
    bar.awake = Awake::Dark;
    let deeds = bar.stage.drop_fingers(bar.now());
    bar.deeds(deeds);
    bar.present()
}

fn main() {
    let words: Vec<String> = std::env::args().skip(1).collect();
    if let [what, file] = words.as_slice()
        && what == "--sheet"
    {
        let mut signs = Signs::new().expect("the font Inter");
        return sheet::write(file, &mut signs).expect("a file for the pictures");
    }
    if words == ["--parts"] {
        if let Err(error) = parts::serve() {
            eprintln!("{error}");
            std::process::exit(1);
        }
        return;
    }
    if let Err(error) = run() {
        eprintln!("dynos-touchbar: {error}");
        if error.is::<device::Stuck>() {
            // SAFETY: it only says who runs this.
            let session = format!("kait2en-touchbar-session@{}.service", unsafe { libc::getuid() });
            // These two words are what the rule of t2-touchbar allows, "restart" is not.
            for word in ["stop", "start"] {
                let _ = Command::new("systemctl").args([word, "--no-ask-password", &session]).status();
            }
        }
        std::process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Sixteen steps of the keys, as /usr/local/lib/dynos/keylight makes them: each one is seen on the bar, and as much as the next.
    #[test]
    fn every_step_of_the_keys_is_a_step_of_the_bar() {
        let all: Vec<f64> = (0..=16).map(|step| beside(power(f64::from(step) / 16.0))).collect();
        assert!((all[0] - LEAST).abs() < 1e-9 && (all[16] - 1.0).abs() < 1e-9, "{all:?}");
        for two in all.windows(2) {
            assert!((two[1] - two[0] - (1.0 - LEAST) / 16.0).abs() < 1e-6, "{all:?}");
        }
        assert!(beside(9.0) <= 1.0 && beside(-1.0) >= LEAST);
    }

    #[test]
    fn a_new_light_is_on_its_way_at_once_and_arrives() {
        let mut glow = Glow::new();
        assert!(!glow.moves(5.0));
        for goal in [0.4, 0.45, 1.0, LEAST] {
            glow.way.to(goal, 5.0);
            assert!(glow.moves(5.0), "to {goal}: not a moment later, or the program sleeps until something else happens");
            let mut now = 5.0;
            while glow.moves(now) && now < 7.0 {
                glow.had = glow.light(now);
                now += FRAME;
            }
            assert!(now < 5.5 && glow.had == power(goal).powf(1.0 / 2.2) as f32, "to {goal}: {} after {:.2} s", glow.had, now - 5.0);
            glow.way.put(goal);
        }
    }
}
