//! The row as it lives: where each thing stands and goes, what a finger does to it, and how it is drawn.
//! Nothing here knows a device or a program. What a touch means comes out as `Deed`s, and `main` does them.

use std::collections::BTreeMap;

use crate::{
    emoji::{CELL, Row},
    lay::{APART, EDGE, ESC, GAP, HEIGHT, HELD, NEAR, SIDE, SIGN, START, TALL, WORDS, width},
    motion::{Roll, Spring},
    paint::{ACCENT, Colour, Frame, HOVER, LINE, QUIET, RED, Signs, TEXT, WHITE},
    scene::{Act, Face, Item, Kind, Level, Scene, Tone},
};

pub const ESCAPE: u16 = 1;
/// The light under a finger.
const TOUCHED: f32 = 0.24;
/// A line for a value that opens beside the strip is so long.
const SLIDE: f32 = 640.0;
const CELL_MOST: f32 = 360.0;
/// A finger that moved less than this only touched.
const TAP: f32 = 8.0;
const TAP_TIME: f64 = 0.25;

#[derive(Clone, Debug, PartialEq)]
pub enum Deed {
    Down(u16),
    Up(u16),
    Do(Act),
    Set(Level, f64),
    /// Where in the song, 0 to 1.
    Seek(f64),
    Cell(&'static str, usize),
    /// For the finger: it was felt, it was let go, there is an end.
    Click,
    Release,
    Stop,
}

struct Live {
    item: Item,
    left: Spring,
    right: Spring,
    there: Spring,
    light: Spring,
    held: Spring,
    value: Spring,
    chosen: Spring,
    /// What it showed before, while that goes.
    before: Option<Face>,
    turned: Spring,
    stays: bool,
}

#[derive(Clone, Debug, PartialEq)]
enum Grip {
    Free,
    Button(String),
    Line { id: String, level: Option<Level>, from: f64, start: f32, long: f32, since: f64, moved: bool, end: bool },
    Pick { id: String, start: f32, moved: bool, over: usize },
    /// The row of emoji, and the one that is meant as long as the finger has not moved.
    Row { id: String, start: f32, one: Option<usize> },
    /// The rest of this touch means nothing.
    Over,
}

pub struct Stage {
    live: Vec<Live>,
    grip: Grip,
    fingers: BTreeMap<u32, f32>,
    accent: Colour,
    /// How far the row of emoji is moved.
    roll: Roll,
}

fn face_wide(face: &Face, signs: &mut Signs) -> f32 {
    let sign = if face.sign.is_empty() { 0.0 } else { SIGN };
    let words = if face.words.is_empty() { 0.0 } else { signs.wide(&face.words, WORDS, even(&face.words)).ceil() };
    sign + words + if sign > 0.0 && words > 0.0 { NEAR } else { 0.0 }
}

/// A clock and a number stand still while they count.
fn even(text: &str) -> bool {
    text.chars().all(|c| c.is_ascii_digit() || ":-".contains(c))
}

fn tail_wide(text: &str, signs: &mut Signs) -> f32 {
    // As wide as it can get: three digits, or the longest the clock was.
    let widest: String = if text.len() <= 3 { "100".into() } else { text.chars().map(|c| if c.is_ascii_digit() { '0' } else { c }).collect() };
    if text.is_empty() { 0.0 } else { signs.wide(&widest, WORDS, true).ceil() }
}

fn natural(item: &Item, signs: &mut Signs) -> f32 {
    match &item.kind {
        Kind::Button => 2.0 * SIDE + face_wide(&item.face, signs),
        Kind::Emoji(_) => SLIDE,
        Kind::Pick { cells, .. } => cells.len() as f32 * (cells.iter().map(|c| face_wide(c, signs)).fold(0.0, f32::max) + 2.0 * SIDE).clamp(TALL + SIDE, CELL_MOST),
        Kind::Line { head, tail, .. } => {
            let (head, tail) = (tail_wide(head, signs), tail_wide(tail, signs));
            2.0 * SIDE + SLIDE + if item.face.sign.is_empty() { 0.0 } else { SIGN + SIDE } + if head > 0.0 { head + SIDE } else { 0.0 } + if tail > 0.0 { tail + SIDE } else { 0.0 }
        }
    }
}

/// Where the line itself is within its item.
fn line_place(item: &Item, left: f32, right: f32, signs: &mut Signs) -> (f32, f32) {
    let Kind::Line { head, tail, .. } = &item.kind else { return (left, right) };
    let (head, tail) = (tail_wide(head, signs), tail_wide(tail, signs));
    let from = left + SIDE + if item.face.sign.is_empty() { 0.0 } else { SIGN + SIDE } + if head > 0.0 { head + SIDE } else { 0.0 };
    (from, right - SIDE - if tail > 0.0 { tail + SIDE } else { 0.0 })
}

/// Every item with its place, from the left.
pub fn lay_out(scene: &Scene, signs: &mut Signs) -> Vec<(Item, f32, f32)> {
    let mut all = vec![(crate::scene::words("esc", "esc", Act::Key(ESCAPE)), EDGE, EDGE + ESC)];
    let from_right = |items: &[Item], mut right: f32, all: &mut Vec<(Item, f32, f32)>, signs: &mut Signs| {
        for one in items.iter().rev() {
            let wide = natural(one, signs);
            all.push((one.clone(), right - wide, right));
            right -= wide + GAP;
        }
        if items.is_empty() { right } else { right + GAP - APART }
    };
    let mut end = from_right(&scene.strip, width() - EDGE, &mut all, signs);
    end = from_right(&scene.chips, end, &mut all, signs);
    end = from_right(&scene.right, end, &mut all, signs);
    let mut start = START;
    for one in &scene.left {
        let wide = natural(one, signs);
        all.push((one.clone(), start, start + wide));
        start += wide + GAP;
    }
    if !scene.left.is_empty() {
        start += APART - GAP;
    }

    // What takes the room that is left shares it; without such a thing the group stands in the middle of the bar.
    let stretches = |one: &Item| one.wide && !matches!(one.kind, Kind::Pick { .. });
    let (gaps, free) = (GAP * scene.middle.len().saturating_sub(1) as f32, end - start);
    let mut sizes: Vec<f32> = scene.middle.iter().map(|one| if stretches(one) { 0.0 } else { natural(one, signs) }).collect();
    let (count, fixed) = (scene.middle.iter().filter(|i| stretches(i)).count(), sizes.iter().sum::<f32>());
    let mut at = start;
    if count > 0 {
        // Words give way to a line, up to half of the room.
        let most = free * 0.5;
        if fixed > most {
            sizes.iter_mut().filter(|s| **s > 0.0).for_each(|s| *s *= most / fixed);
        }
        let share = (free - gaps - sizes.iter().sum::<f32>()) / count as f32;
        for (size, one) in sizes.iter_mut().zip(&scene.middle) {
            if stretches(one) {
                *size = share;
            }
        }
    } else {
        let long = fixed + gaps;
        if long > free {
            sizes.iter_mut().for_each(|s| *s *= (free - gaps) / fixed);
        } else {
            at = ((width() - long) / 2.0).clamp(start, end - long);
        }
    }
    for (one, wide) in scene.middle.iter().zip(sizes) {
        all.push((one.clone(), at, at + wide));
        at += wide + GAP;
    }
    all
}

impl Stage {
    pub fn new() -> Self {
        Self { live: vec![], grip: Grip::Free, fingers: BTreeMap::new(), accent: ACCENT, roll: Roll::new(0.0) }
    }

    pub fn set_accent(&mut self, accent: Colour) {
        self.accent = accent;
    }

    /// Nothing is on its way.
    pub fn still(&self, now: f64) -> bool {
        self.roll.still(now) && self.live.iter().all(|l| [&l.left, &l.right, &l.there, &l.light, &l.held, &l.value, &l.chosen, &l.turned].iter().all(|s| s.still(now)))
    }

    pub fn touched(&self) -> bool {
        !self.fingers.is_empty()
    }

    /// A new row. What was there goes to its new place, the rest comes and goes where it is.
    pub fn show(&mut self, scene: &Scene, now: f64, signs: &mut Signs) {
        self.live.iter_mut().for_each(|l| l.stays = false);
        for (new, left, right) in lay_out(scene, signs) {
            let value = if let Kind::Line { value, .. } = new.kind { value } else { 0.0 };
            let chosen = if let Kind::Pick { at, .. } = new.kind { at.unwrap_or(0) as f64 } else { 0.0 };
            if let Kind::Emoji(row) = &new.kind {
                let most = f64::from(row.long() - (right - left));
                if self.live.iter().any(|l| l.item.id == new.id && l.there.goal > 0.0) { self.roll.most = most.max(0.0) } else { self.roll = Roll::new(most) }
            }
            let Some(old) = self.live.iter_mut().find(|l| l.item.id == new.id) else {
                let (wide, far) = (f64::from(right - left), 480.0);
                let mut there = Spring::at(0.0, far, 0.004);
                there.to(1.0, now);
                self.live.push(Live {
                    left: Spring::at(f64::from(left), far, 0.25), right: Spring::at(f64::from(right), far, 0.25), there,
                    light: Spring::at(0.0, 480.0, 0.004), held: Spring::at(0.0, f64::from(TALL), 0.01), value: Spring::at(value, wide.min(640.0), 0.0005),
                    chosen: Spring::at(chosen, 320.0, 0.002), before: None, turned: Spring::at(1.0, 240.0, 0.004), stays: true, item: new,
                });
                continue;
            };
            old.stays = true;
            old.there.to(1.0, now);
            old.left.to(f64::from(left), now);
            old.right.to(f64::from(right), now);
            let in_hand = match &self.grip {
                Grip::Line { id, .. } | Grip::Pick { id, .. } => *id == new.id,
                _ => false,
            };
            if !in_hand {
                match new.kind {
                    Kind::Line { runs: true, .. } if (value - old.value.goal).abs() < 0.05 => old.value.put(value),
                    _ => old.value.to(value, now),
                }
                old.chosen.to(chosen, now);
            }
            if new.face != old.item.face && !(even(&new.face.words) && !new.face.words.is_empty()) {
                old.before = Some(old.item.face.clone());
                old.turned.put(0.0);
                old.turned.to(1.0, now);
            }
            old.item = new;
        }
        for gone in self.live.iter_mut().filter(|l| !l.stays) {
            gone.there.to(0.0, now);
            gone.light.to(0.0, now);
        }
        // Its button went away under the finger.
        let lost = match &self.grip {
            Grip::Button(id) | Grip::Line { id, .. } | Grip::Pick { id, .. } | Grip::Row { id, .. } => !self.live.iter().any(|l| l.stays && l.item.id == *id),
            _ => false,
        };
        if lost {
            self.grip = Grip::Over;
        }
    }

    /// At once in its place: when the bar lights up, and for pictures.
    pub fn settle(&mut self) {
        self.live.retain(|l| l.stays);
        for l in &mut self.live {
            for s in [&mut l.left, &mut l.right, &mut l.there, &mut l.light, &mut l.held, &mut l.value, &mut l.chosen, &mut l.turned] {
                let goal = s.goal;
                s.put(goal);
            }
        }
    }

    // ---- fingers ----

    fn hit(&self, x: f32) -> Option<usize> {
        self.live.iter().position(|l| l.stays && f64::from(x) >= l.left.goal - f64::from(GAP / 2.0) && f64::from(x) < l.right.goal + f64::from(GAP / 2.0) && answers(&l.item))
    }

    fn light(&mut self, id: &str, on: bool, now: f64) {
        if let Some(l) = self.live.iter_mut().find(|l| l.item.id == id) {
            if on { l.light.put(1.0) } else { l.light.to(0.0, now) }
        }
    }

    pub fn down(&mut self, finger: u32, x: f32, now: f64, signs: &mut Signs) -> Vec<Deed> {
        self.fingers.insert(finger, x);
        if self.fingers.len() > 1 {
            return self.together(now, signs);
        }
        let Some(i) = self.hit(x) else {
            self.grip = Grip::Over;
            return vec![];
        };
        let l = &mut self.live[i];
        let id = l.item.id.clone();
        match l.item.kind.clone() {
            Kind::Button => {
                l.light.put(1.0);
                let act = l.item.act.clone();
                match act {
                    Act::Key(key) => {
                        self.grip = Grip::Button(id);
                        vec![Deed::Down(key), Deed::Click]
                    }
                    // The line opens under the finger, which already holds it. Open already: this is for closing it.
                    Act::Slide(level) if !l.item.on => {
                        self.grip = Grip::Button(id);
                        vec![Deed::Do(Act::Slide(level)), Deed::Click]
                    }
                    _ => {
                        self.grip = Grip::Button(id);
                        vec![Deed::Click]
                    }
                }
            }
            Kind::Line { .. } => {
                let (from, to) = line_place(&l.item, l.left.goal as f32, l.right.goal as f32, signs);
                let level = level_of(&l.item);
                l.held.to(1.0, now);
                self.grip = Grip::Line { id, level, from: l.value.value(now), start: x, long: to - from, since: now, moved: false, end: false };
                vec![Deed::Click]
            }
            Kind::Emoji(row) => {
                let still = self.roll.hold(f64::from(x), now);
                let one = row.at(x - l.left.goal as f32 + self.roll.value(now) as f32).filter(|_| still);
                if let Some(one) = one {
                    l.chosen.put(one as f64);
                    l.light.put(1.0);
                }
                self.grip = Grip::Row { id, start: x, one };
                if one.is_some() { vec![Deed::Click] } else { vec![] }
            }
            Kind::Pick { cells, .. } => {
                let over = cell_at(l.left.goal as f32, l.right.goal as f32, cells.len(), x);
                l.chosen.to(over as f64, now);
                l.light.put(1.0);
                self.grip = Grip::Pick { id, start: x, moved: false, over };
                vec![Deed::Click]
            }
        }
    }

    /// The line that a button of the strip opened: the finger that touched the button holds it.
    pub fn take(&mut self, level: Level, now: f64, signs: &mut Signs) {
        let Some(x) = self.middle() else { return };
        if let Some(l) = self.live.iter_mut().find(|l| l.stays && level_of(&l.item) == Some(level)) {
            let (from, to) = line_place(&l.item, l.left.goal as f32, l.right.goal as f32, signs);
            l.held.to(1.0, now);
            // It has not tapped the line, however short it stays.
            let grip = Grip::Line { id: l.item.id.clone(), level: Some(level), from: l.value.value(now), start: x, long: to - from, since: now - 1.0, moved: false, end: false };
            let before = std::mem::replace(&mut self.grip, grip);
            if let Grip::Button(id) = before {
                self.light(&id, false, now);
            }
        }
    }

    fn middle(&self) -> Option<f32> {
        (!self.fingers.is_empty()).then(|| self.fingers.values().sum::<f32>() / self.fingers.len() as f32)
    }

    /// Two fingers anywhere are the sound, three the light.
    fn together(&mut self, now: f64, signs: &mut Signs) -> Vec<Deed> {
        let level = if self.fingers.len() == 2 { Level::Sound } else { Level::Light };
        let mut deeds = self.let_go(now);
        self.grip = Grip::Over;
        let _ = signs;
        deeds.push(Deed::Do(Act::Slide(level)));
        deeds
    }

    /// Ends what one finger was doing without doing it.
    fn let_go(&mut self, now: f64) -> Vec<Deed> {
        match std::mem::replace(&mut self.grip, Grip::Free) {
            Grip::Button(id) => {
                self.light(&id, false, now);
                match self.live.iter().find(|l| l.item.id == id).map(|l| l.item.act.clone()) {
                    Some(Act::Key(key)) => vec![Deed::Up(key)],
                    _ => vec![],
                }
            }
            Grip::Line { id, .. } => {
                if let Some(l) = self.live.iter_mut().find(|l| l.item.id == id) {
                    l.held.to(0.0, now);
                }
                vec![]
            }
            Grip::Pick { id, .. } => {
                self.light(&id, false, now);
                if let Some(l) = self.live.iter_mut().find(|l| l.item.id == id)
                    && let Kind::Pick { at, .. } = l.item.kind
                {
                    l.chosen.to(at.unwrap_or(0) as f64, now);
                }
                vec![]
            }
            Grip::Row { id, .. } => {
                self.light(&id, false, now);
                self.roll.hold(0.0, now);
                self.roll.let_go(now);
                vec![]
            }
            _ => vec![],
        }
    }

    pub fn moved(&mut self, finger: u32, x: f32, now: f64) -> Vec<Deed> {
        if self.fingers.insert(finger, x).is_none() {
            self.fingers.remove(&finger);
            return vec![];
        }
        let x = self.middle().unwrap_or(x);
        match self.grip.clone() {
            // The light goes with the finger to the next button; a key stays the one that was pressed.
            Grip::Button(id) => {
                let Some(i) = self.hit(x) else {
                    if self.key_of(&id).is_none() {
                        self.light(&id, false, now);
                    }
                    return vec![];
                };
                let next = &self.live[i].item;
                if next.id == id {
                    if self.live[i].light.goal < 1.0 {
                        self.live[i].light.put(1.0);
                    }
                    return vec![];
                }
                if self.key_of(&id).is_some() || !matches!(next.kind, Kind::Button) || matches!(next.act, Act::Key(_) | Act::Slide(_)) {
                    if self.key_of(&id).is_none() {
                        self.light(&id, false, now);
                    }
                    return vec![];
                }
                let next = next.id.clone();
                self.light(&id, false, now);
                self.light(&next, true, now);
                self.grip = Grip::Button(next);
                vec![Deed::Click]
            }
            Grip::Line { id, level, from, start, long, since, moved, end } => {
                let moved = moved || (x - start).abs() > TAP;
                let value = from + f64::from((x - start) / long);
                let kept = value.clamp(0.0, 1.0);
                // From an end it comes back at once: the way that was too far does not count.
                let start = if value == kept { start } else { x - (kept - from) as f32 * long };
                let ends = value != kept;
                self.grip = Grip::Line { id: id.clone(), level, from, start, long, since, moved, end: ends };
                if !moved {
                    return vec![];
                }
                let Some(l) = self.live.iter_mut().find(|l| l.item.id == id) else { return vec![] };
                let same = l.value.goal == kept && l.value.still(now);
                l.value.put(kept);
                let mut deeds = vec![];
                if let (Some(level), false) = (level, same) {
                    deeds.push(Deed::Set(level, kept));
                }
                if ends && !end {
                    deeds.push(Deed::Stop);
                }
                deeds
            }
            Grip::Pick { id, start, moved, over } => {
                let moved = moved || (x - start).abs() > TAP;
                let Some(l) = self.live.iter_mut().find(|l| l.item.id == id) else { return vec![] };
                let Kind::Pick { cells, .. } = &l.item.kind else { return vec![] };
                let (left, right) = (l.left.goal as f32, l.right.goal as f32);
                let now_over = cell_at(left, right, cells.len(), x);
                if moved {
                    let one = (right - left) / cells.len() as f32;
                    l.chosen.put(f64::from((x - left) / one - 0.5).clamp(0.0, cells.len() as f64 - 1.0));
                }
                self.grip = Grip::Pick { id, start, moved, over: now_over };
                if now_over == over { vec![] } else { vec![Deed::Click] }
            }
            Grip::Row { id, start, one } => {
                if one.is_none() || (x - start).abs() > TAP {
                    if one.is_some() {
                        self.light(&id, false, now);
                        self.grip = Grip::Row { id, start, one: None };
                    }
                    self.roll.follow(f64::from(x), now);
                }
                vec![]
            }
            _ => vec![],
        }
    }

    fn key_of(&self, id: &str) -> Option<u16> {
        self.live.iter().find(|l| l.item.id == id).and_then(|l| if let Act::Key(key) = l.item.act { Some(key) } else { None })
    }

    pub fn up(&mut self, finger: u32, now: f64, signs: &mut Signs) -> Vec<Deed> {
        let last = self.fingers.remove(&finger);
        if !self.fingers.is_empty() {
            // One of several: the line does not jump to the ones that stay.
            if let Grip::Line { .. } = self.grip {
                self.let_go(now);
                self.grip = Grip::Over;
            }
            return vec![];
        }
        let Some(x) = last else { return vec![] };
        match std::mem::replace(&mut self.grip, Grip::Free) {
            Grip::Button(id) => {
                let lit = self.live.iter().any(|l| l.item.id == id && l.light.goal > 0.0);
                self.light(&id, false, now);
                let act = self.live.iter().find(|l| l.item.id == id).map(|l| l.item.act.clone());
                match act {
                    Some(Act::Key(key)) => vec![Deed::Up(key), Deed::Release],
                    Some(Act::Slide(_)) if lit => vec![Deed::Do(Act::Page(crate::scene::Page::App)), Deed::Release],
                    Some(Act::Slide(_)) | None => vec![Deed::Release],
                    Some(act) if lit => vec![Deed::Do(act), Deed::Release],
                    Some(_) => vec![],
                }
            }
            Grip::Line { id, level, start, since, moved, .. } => {
                let Some(l) = self.live.iter_mut().find(|l| l.item.id == id) else { return vec![] };
                l.held.to(0.0, now);
                let (from, to) = line_place(&l.item, l.left.goal as f32, l.right.goal as f32, signs);
                let tapped = !moved && now - since < TAP_TIME;
                if tapped && !l.item.face.sign.is_empty() && start < from - SIDE / 2.0 {
                    let act = l.item.act.clone();
                    return if act == Act::None { vec![] } else { vec![Deed::Do(act), Deed::Release] };
                }
                if tapped {
                    l.value.to(f64::from((x - from) / (to - from)).clamp(0.0, 1.0), now);
                } else if !moved {
                    return vec![Deed::Release];
                }
                let value = l.value.goal;
                match level {
                    Some(level) => vec![Deed::Set(level, value), Deed::Release],
                    None => vec![Deed::Seek(value), Deed::Release],
                }
            }
            Grip::Pick { id, over, .. } => {
                let Some(l) = self.live.iter_mut().find(|l| l.item.id == id) else { return vec![] };
                l.light.to(0.0, now);
                l.chosen.to(over as f64, now);
                let Kind::Pick { does, .. } = l.item.kind else { return vec![] };
                vec![Deed::Cell(does, over), Deed::Release]
            }
            Grip::Row { id, one, .. } => {
                self.light(&id, false, now);
                self.roll.let_go(now);
                one.map_or(vec![], |one| vec![Deed::Cell("emoji", one), Deed::Release])
            }
            _ => vec![],
        }
    }

    pub fn shows_emoji(&self) -> bool {
        self.live.iter().any(|l| matches!(l.item.kind, Kind::Emoji(_)))
    }

    /// To the beginning of the next group of emoji; after the last one to the first.
    pub fn next_group(&mut self, now: f64) {
        let Some((row, room)) = self.live.iter().find_map(|l| if let (true, Kind::Emoji(row)) = (l.stays, &l.item.kind) { Some((row.clone(), l.right.goal - l.left.goal)) } else { None }) else { return };
        let at = self.roll.value(now);
        let next = row.starts.iter().map(|s| f64::from(row.place(*s))).find(|p| *p > at + 1.0 && at + 1.0 < self.roll.most).unwrap_or(0.0);
        self.roll.go(next, room, now);
    }

    /// The bar goes dark, or something takes it over.
    pub fn drop_fingers(&mut self, now: f64) -> Vec<Deed> {
        let deeds = self.let_go(now);
        self.fingers.clear();
        deeds
    }

    // ---- drawing ----

    pub fn draw(&mut self, frame: &mut Frame, now: f64, signs: &mut Signs) {
        frame.clear();
        self.roll.tick(now);
        self.live.retain(|l| l.stays || !l.there.still(now));
        for l in &self.live {
            if let Kind::Emoji(row) = &l.item.kind {
                draw_row(l, row, &self.roll, frame, now, signs);
            } else {
                draw(l, frame, now, signs, self.accent);
            }
        }
    }
}

fn level_of(item: &Item) -> Option<Level> {
    match item.id.as_str() {
        "line light" => Some(Level::Light),
        "line sound" => Some(Level::Sound),
        "line keys" => Some(Level::Keys),
        _ => None,
    }
}

fn answers(item: &Item) -> bool {
    match item.kind {
        Kind::Button => item.act != Act::None,
        Kind::Pick { .. } | Kind::Emoji(_) => true,
        Kind::Line { .. } => level_of(item).is_some() || item.act == Act::Seek,
    }
}

fn cell_at(left: f32, right: f32, count: usize, x: f32) -> usize {
    (((x - left) / (right - left) * count as f32).max(0.0) as usize).min(count.saturating_sub(1))
}

/// Sign and words in the middle between `left` and `right`.
#[allow(clippy::too_many_arguments)]
fn put_face(face: &Face, left: f32, right: f32, colour: Colour, alpha: f32, frame: &mut Frame, signs: &mut Signs) {
    let clip = (left, right);
    let room = right - left - 2.0 * SIDE + 1.0;
    let sign = if face.sign.is_empty() { 0.0 } else { SIGN };
    let near = if sign > 0.0 && !face.words.is_empty() { NEAR } else { 0.0 };
    let words = (!face.words.is_empty()).then(|| signs.text(&face.words, WORDS, Some((room - sign - near).max(1.0)), even(&face.words)));
    let wide = sign + near + words.as_ref().map_or(0.0, |w| w.advance);
    let mut x = (left + right - wide) / 2.0;
    if sign > 0.0 {
        let mask = signs.glyph(&face.sign, SIGN);
        frame.put(&mask, x, (HEIGHT - SIGN) / 2.0, colour, alpha, clip);
        x += sign + near;
    }
    if let Some(words) = words {
        frame.put(&words, x, base(), colour, alpha, clip);
    }
}

/// The line that letters stand on: capitals of Inter are 0.727 of their size, and stand in the middle.
fn base() -> f32 {
    HEIGHT / 2.0 + WORDS * 0.727 / 2.0
}

/// What is in sight of the row; where it goes on, its light goes as at every edge of dynOS (look/EdgeFade.js).
fn draw_row(l: &Live, row: &Row, roll: &Roll, frame: &mut Frame, now: f64, signs: &mut Signs) {
    let (left, right, there) = (l.left.value(now) as f32, l.right.value(now) as f32, l.there.value(now) as f32);
    let at = roll.value(now) as f32;
    let edge = ((right - left) / 6.0).clamp(1.0, 2.0 * 36.0);
    let (before, after) = ((at / edge).clamp(0.0, 1.0), ((roll.most as f32 - at) / edge).clamp(0.0, 1.0));
    let ink = |x: f32| {
        let of = |far: f32, much: f32| { let u = (1.0 - far / edge).clamp(0.0, 1.0); 1.0 - 0.96 * much * (1.0 - (-3.2 * u * u).exp()) / (1.0 - (-3.2f32).exp()) };
        there * of(x - left, before) * of(right - x, after)
    };
    let light = l.light.value(now) as f32;
    for i in row.from(at)..row.all.len() {
        let x = left + row.place(i) - at;
        if x >= right {
            break;
        }
        if light > 0.0 && l.chosen.goal as usize == i && x >= left && x + CELL <= right {
            frame.capsule(x + 2.0, x + CELL - 2.0, TALL, WHITE, TOUCHED * light * ink(x + CELL / 2.0));
        }
        if i > 0 && row.starts.contains(&i) && x - APART / 2.0 - 1.0 > left {
            let middle = x - APART / 2.0;
            frame.capsule(middle - 1.0, middle + 1.0, SIGN, WHITE, LINE * ink(middle));
        }
        if let Some(one) = signs.pictures().and_then(|p| p.picture(row.all[i].0)) {
            frame.picture(&one, x + (CELL - one.width as f32) / 2.0, (left, right), ink);
        }
    }
    // The line after the last one in sight.
    if let Some(next) = row.starts.iter().map(|s| left + row.place(*s) - at - APART / 2.0).find(|m| *m + APART / 2.0 >= right && *m + 1.0 < right) {
        frame.capsule(next - 1.0, next + 1.0, SIGN, WHITE, LINE * ink(next));
    }
}

fn draw(l: &Live, frame: &mut Frame, now: f64, signs: &mut Signs, accent: Colour) {
    let there = l.there.value(now) as f32;
    let (left, right) = (l.left.value(now) as f32, l.right.value(now) as f32);
    let light = l.light.value(now) as f32;
    let one = &l.item;
    let ink = there * if one.tone == Tone::Quiet { QUIET } else { 1.0 };
    match &one.kind {
        Kind::Button => {
            let fill = one.tone == Tone::Main || one.on;
            if fill {
                frame.capsule(left, right, TALL, accent, there);
            } else if one.wide && matches!(one.act, Act::Press(_)) {
                frame.capsule(left, right, TALL, WHITE, HOVER * there);
            }
            let (colour, strength) = if one.tone == Tone::Red { (RED, 1.0) } else { (WHITE, TOUCHED) };
            frame.capsule(left, right, TALL, colour, strength * light * there);
            let turned = l.turned.value(now) as f32;
            if let Some(before) = l.before.as_ref().filter(|_| turned < 1.0) {
                put_face(before, left, right, TEXT, ink * (1.0 - turned), frame, signs);
            }
            put_face(&one.face, left, right, TEXT, ink * turned, frame, signs);
        }
        Kind::Emoji(_) => {}
        Kind::Pick { cells, at, .. } => {
            let wide = (right - left) / cells.len().max(1) as f32;
            frame.capsule(left, right, TALL, WHITE, HOVER * there);
            let chosen = l.chosen.value(now) as f32;
            if at.is_some() || light > 0.0 {
                let from = left + chosen * wide;
                frame.capsule(from + EDGE, from + wide - EDGE, TALL - 2.0 * EDGE, WHITE, (TOUCHED + 0.12 * light) * there);
            }
            for (i, cell) in cells.iter().enumerate() {
                let near = (1.0 - (i as f32 - chosen).abs()).clamp(0.0, 1.0);
                put_face(cell, left + i as f32 * wide, left + (i + 1) as f32 * wide, TEXT, there * (QUIET + (1.0 - QUIET) * near), frame, signs);
            }
        }
        Kind::Line { head, tail, .. } => {
            let (from, to) = line_place(one, left, right, signs);
            let (value, held) = (l.value.value(now) as f32, l.held.value(now) as f32);
            let thick = GAP + (HELD - GAP) * held;
            frame.capsule(from, to, thick, WHITE, (LINE + 0.1 * held) * there);
            if value > 0.0 {
                frame.capsule(from, from + ((to - from) * value).max(thick), thick, TEXT, there);
            }
            if !one.face.sign.is_empty() {
                let mask = signs.glyph(&one.face.sign, SIGN);
                frame.put(&mask, left + SIDE, (HEIGHT - SIGN) / 2.0, TEXT, there, (left, right));
            }
            let level = level_of(one).is_some();
            if !head.is_empty() {
                let text = signs.text(head, WORDS, None, true);
                frame.put(&text, from - SIDE - text.advance, base(), TEXT, there, (left, right));
            }
            if !tail.is_empty() {
                let said = if level { format!("{}", (value * 100.0).round()) } else { tail.clone() };
                let text = signs.text(&said, WORDS, None, true);
                frame.put(&text, right - SIDE - text.advance, base(), TEXT, QUIET * there, (left, right));
            }
        }
    }
}



#[cfg(test)]
mod tests {
    use super::*;
    use crate::scene::{Page, World, compose};

    /// The page with its row, open and at rest. None: no font for emoji here.
    fn open() -> Option<(Stage, Signs, World, f32, f32)> {
        let mut signs = Signs::new().expect("Inter");
        let row = signs.pictures()?.row(&["🎉", "👍"]);
        let world = World { page: Page::Emoji, emoji: row.into(), own: crate::sheet::own(), ..World::default() };
        let mut stage = Stage::new();
        stage.show(&compose(&world), 0.0, &mut signs);
        stage.settle();
        let l = stage.live.iter().find(|l| matches!(l.item.kind, Kind::Emoji(_)))?;
        let (left, right) = (l.left.goal as f32, l.right.goal as f32);
        Some((stage, signs, world, left, right))
    }
    fn picture(stage: &mut Stage, signs: &mut Signs, now: f64) -> Frame {
        let mut frame = Frame::new(width() as usize, HEIGHT as usize);
        stage.draw(&mut frame, now, signs);
        frame
    }

    #[test]
    fn a_tap_types_one_and_the_row_stays() {
        let Some((mut stage, mut signs, world, left, right)) = open() else { return };
        assert!(right - left > 10.0 * CELL, "room for more than ten: {}", right - left);
        for (i, name) in [(0, "🎉"), (1, "👍"), (2, "😀"), (4, "😄")] {
            let x = left + world.emoji.place(i) + CELL / 2.0;
            assert_eq!(stage.down(1, x, 1.0, &mut signs), [Deed::Click]);
            assert!(stage.moved(1, x + TAP - 1.0, 1.05).is_empty());
            assert_eq!(stage.up(1, 1.1, &mut signs), [Deed::Cell("emoji", i), Deed::Release]);
            assert_eq!(world.emoji.all[i].1, name);
        }
        assert_eq!(stage.roll.value(2.0), 0.0);
        // Between the last used and the first group there is nothing.
        assert!(stage.down(1, left + 2.0 * CELL + APART / 2.0, 3.0, &mut signs).is_empty() && stage.up(1, 3.1, &mut signs).is_empty());
    }

    #[test]
    fn a_swipe_moves_it_types_nothing_and_comes_to_rest() {
        let Some((mut stage, mut signs, _, left, _)) = open() else { return };
        let first = picture(&mut stage, &mut signs, 0.9);
        stage.down(1, left + 600.0, 1.0, &mut signs);
        for i in 1..=6 {
            assert!(stage.moved(1, left + 600.0 - 60.0 * i as f32, 1.0 + f64::from(i) * 0.016).is_empty());
        }
        assert!(stage.up(1, 1.096, &mut signs).is_empty());
        assert!(!stage.still(1.1));
        // A finger that stops it types nothing either.
        stage.down(1, left + 100.0, 1.2, &mut signs);
        assert!(stage.up(1, 1.25, &mut signs).is_empty());
        let mut now = 1.25;
        while !stage.still(now) && now < 9.0 {
            now += 1.0 / 60.0;
            picture(&mut stage, &mut signs, now);
        }
        assert!(now < 4.0 && stage.roll.value(now) > 300.0);
        let (a, b) = (picture(&mut stage, &mut signs, now), picture(&mut stage, &mut signs, now + 5.0));
        assert!(a.pixels == b.pixels && a.pixels != first.pixels);
    }

    #[test]
    fn from_group_to_group_and_round() {
        let Some((mut stage, mut signs, world, left, right)) = open() else { return };
        let row = world.emoji.clone();
        let mut now = 1.0;
        for start in row.starts.iter().skip(1) {
            stage.next_group(now);
            now += 3.0;
            picture(&mut stage, &mut signs, now);
            assert!(stage.still(now));
            assert_eq!(stage.roll.value(now), f64::from(row.place(*start)).min(f64::from(row.long() - (right - left))));
        }
        stage.next_group(now);
        // At most one more: the last group begins before the end of the row.
        if stage.roll.value(now + 3.0) != 0.0 {
            stage.next_group(now + 3.0);
        }
        assert_eq!(stage.roll.value(now + 9.0), 0.0);
    }

    #[test]
    fn it_stays_between_its_neighbours_and_goes_when_locked() {
        let Some((mut stage, mut signs, mut world, left, right)) = open() else { return };
        stage.roll.go(500.0, f64::from(right - left), 0.5);
        let frame = picture(&mut stage, &mut signs, 9.0);
        // Colour is only in the row: everything else here is grey.
        for (i, p) in frame.pixels.iter().enumerate() {
            let (x, c) = ((i % frame.width) as f32, [(p >> 16) & 255, (p >> 8) & 255, p & 255]);
            if x < left || x >= right {
                assert!(c.iter().max().unwrap() - c.iter().min().unwrap() < 8 || x > right + 2.0 * TALL, "{x}: {c:?}");
            }
        }
        assert!(stage.shows_emoji());
        world.locked = true;
        stage.show(&compose(&world), 10.0, &mut signs);
        assert!(stage.down(1, left + 200.0, 10.1, &mut signs).is_empty());
        picture(&mut stage, &mut signs, 12.0);
        assert!(!stage.shows_emoji());
    }

    /// What a second of sliding costs; for a look: cargo test -- --nocapture costs
    #[test]
    fn costs() {
        let Some((mut stage, mut signs, _, left, _)) = open() else { return };
        stage.down(1, left + 900.0, 1.0, &mut signs);
        (1..=6).for_each(|i| { stage.moved(1, left + 900.0 - 130.0 * i as f32, 1.0 + f64::from(i) * 0.016); });
        stage.up(1, 1.096, &mut signs);
        let (began, mut all, mut now) = (std::time::Instant::now(), 0, 1.1);
        while !stage.still(now) {
            picture(&mut stage, &mut signs, now);
            (all, now) = (all + 1, now + 1.0 / 60.0);
        }
        eprintln!("{all} pictures, {:.2} ms each, {:.0} px far", began.elapsed().as_secs_f64() * 1000.0 / f64::from(all), stage.roll.value(now));
    }
}
