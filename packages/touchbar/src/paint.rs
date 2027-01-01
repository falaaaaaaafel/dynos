//! What is drawn on: a frame of the bar, and the signs and words that are put on it. A sign is made once and kept.

use std::{collections::HashMap, rc::Rc};

use ab_glyph::{Font, FontRef, PxScale, ScaleFont, VariableFont, point};
use tiny_skia::{FillRule, LineCap, LineJoin, Mask as Cover, Paint, Pixmap, Stroke, Transform};

use crate::{
    emoji::{Picture, Pictures},
    lay, svg,
};

pub type Colour = [u8; 3];
/// Those of the desktop when it is dark (look/Look.qml).
pub const TEXT: Colour = [0xf5, 0xf5, 0xf7];
pub const WHITE: Colour = [255, 255, 255];
pub const ACCENT: Colour = [0x0a, 0x84, 0xff];
pub const RED: Colour = [0xff, 0x3b, 0x30];
pub const QUIET: f32 = 0.6;
pub const LINE: f32 = 0.14;
pub const HOVER: f32 = 0.12;

pub struct Frame {
    pub width: usize,
    pub height: usize,
    pub pixels: Vec<u32>,
}

impl Frame {
    pub fn new(width: usize, height: usize) -> Self {
        Self { width, height, pixels: vec![0; width * height] }
    }

    pub fn clear(&mut self) {
        self.pixels.fill(0);
    }

    fn blend(&mut self, i: usize, colour: Colour, alpha: f32) {
        let a = (alpha.clamp(0.0, 1.0) * 256.0) as u32;
        let old = self.pixels[i];
        let mix = |shift: u32, new: u8| {
            let was = (old >> shift) & 0xff;
            ((was * (256 - a) + u32::from(new) * a) >> 8) << shift
        };
        self.pixels[i] = mix(16, colour[0]) | mix(8, colour[1]) | mix(0, colour[2]);
    }

    /// A bar with round ends; its edges lie where they are, also between two pixels.
    pub fn capsule(&mut self, left: f32, right: f32, high: f32, colour: Colour, alpha: f32) {
        self.block(left, right, high, high / 2.0, colour, alpha);
    }

    /// In the middle of the bar, `high` pixels high, with corners of `radius`.
    pub fn block(&mut self, left: f32, right: f32, high: f32, radius: f32, colour: Colour, alpha: f32) {
        if right - left <= 0.0 || alpha <= 0.0 || high <= 0.0 {
            return;
        }
        let (cx, cy) = ((left + right) / 2.0, self.height as f32 / 2.0);
        let (hw, hh) = ((right - left) / 2.0, high / 2.0);
        let r = radius.min(hw).min(hh);
        let (x0, x1) = ((left - 1.0).floor().max(0.0) as usize, ((right + 1.0).ceil().max(0.0) as usize).min(self.width));
        let (y0, y1) = ((cy - hh - 1.0).floor().max(0.0) as usize, ((cy + hh + 1.0).ceil() as usize).min(self.height));
        for y in y0..y1 {
            let dy = ((y as f32 + 0.5 - cy).abs() - hh + r).max(0.0);
            for x in x0..x1 {
                let qx = (x as f32 + 0.5 - cx).abs() - hw + r;
                let d = if qx > 0.0 && dy > 0.0 { (qx * qx + dy * dy).sqrt() - r } else { qx.max(dy) - r };
                if d < 0.5 {
                    self.blend(y * self.width + x, colour, alpha * (0.5 - d).min(1.0));
                }
            }
        }
    }

    /// `mask` with its top left corner at `x`, `y`; nothing outside `clip` (columns).
    pub fn put(&mut self, mask: &Mask, x: f32, y: f32, colour: Colour, alpha: f32, clip: (f32, f32)) {
        if alpha <= 0.004 {
            return;
        }
        let (x, y) = (x.round() as i32 + mask.left, y.round() as i32 + mask.top);
        let (low, high) = ((clip.0.max(0.0)) as i32, (clip.1.min(self.width as f32)) as i32);
        for row in 0..mask.height as i32 {
            let to = y + row;
            if to < 0 || to >= self.height as i32 {
                continue;
            }
            for column in (low - x).max(0)..(high - x).min(mask.width as i32) {
                let cover = mask.cover[row as usize * mask.width + column as usize];
                if cover > 0 {
                    self.blend(to as usize * self.width + (x + column) as usize, colour, alpha * f32::from(cover) / 255.0);
                }
            }
        }
    }
}

impl Frame {
    /// A picture with its left edge at `x`, in the middle of the height. `ink` says how light each column is.
    pub fn picture(&mut self, one: &Picture, x: f32, clip: (f32, f32), ink: impl Fn(f32) -> f32) {
        let (x, y) = (x.round() as i32, (self.height as i32 - one.height as i32) / 2);
        let (low, high) = (clip.0.max(0.0) as i32, clip.1.min(self.width as f32) as i32);
        for column in (low - x).max(0)..(high - x).min(one.width as i32) {
            let light = (ink((x + column) as f32 + 0.5).clamp(0.0, 1.0) * 256.0) as u32;
            for row in (-y).max(0)..(self.height as i32 - y).min(one.height as i32) {
                let [r, g, b, a] = one.pixels[row as usize * one.width + column as usize];
                if a > 0 && light > 0 {
                    let at = &mut self.pixels[(y + row) as usize * self.width + (x + column) as usize];
                    let (old, rest) = (*at, 255 * 256 - u32::from(a) * light);
                    let mix = |shift: u32, new: u8| ((((old >> shift) & 0xff) * rest / 255 + u32::from(new) * light) >> 8).min(255) << shift;
                    *at = mix(16, r) | mix(8, g) | mix(0, b);
                }
            }
        }
    }
}

/// How much of each pixel something covers.
pub struct Mask {
    pub width: usize,
    pub height: usize,
    pub left: i32,
    pub top: i32,
    pub cover: Vec<u8>,
    /// How far the next thing stands from here.
    pub advance: f32,
}

pub struct Signs {
    font: FontRef<'static>,
    other: Option<FontRef<'static>>,
    asked: bool,
    known: HashMap<String, Rc<Mask>>,
    /// Opened when they are wanted for the first time. None in it: there is no such font.
    pictures: Option<Option<Pictures>>,
}

/// The file stays mapped as long as the program runs: its pages are shared with every other program that has it open.
fn map(path: &str) -> Option<&'static [u8]> {
    use std::os::fd::AsRawFd;
    let file = std::fs::File::open(path).ok()?;
    let size = file.metadata().ok()?.len() as usize;
    if size == 0 {
        return None;
    }
    // SAFETY: a private read-only mapping of a whole file, never unmapped.
    unsafe {
        let at = libc::mmap(std::ptr::null_mut(), size, libc::PROT_READ, libc::MAP_PRIVATE, file.as_raw_fd(), 0);
        (at != libc::MAP_FAILED).then(|| std::slice::from_raw_parts(at.cast::<u8>(), size))
    }
}

fn open(path: &str, index: u32) -> Option<FontRef<'static>> {
    let mut font = FontRef::try_from_slice_and_index(map(path)?, index).ok()?;
    font.set_variation(b"wght", 500.0);
    font.set_variation(b"opsz", 14.0);
    Some(font)
}

const FONTS: [&str; 3] = ["/usr/share/fonts/inter/InterVariable.ttf", "/usr/share/fonts/TTF/InterVariable.ttf", "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf"];

const EMOJI: &str = "/usr/share/fonts/noto/NotoColorEmoji.ttf";

impl Signs {
    pub fn new() -> Option<Self> {
        Some(Self { font: FONTS.iter().find_map(|path| open(path, 0))?, other: None, asked: false, known: HashMap::new(), pictures: None })
    }

    pub fn forget_pictures(&mut self) {
        if let Some(Some(all)) = &mut self.pictures {
            all.forget();
        }
    }

    /// The emoji, if there is a font with pictures of them.
    pub fn pictures(&mut self) -> Option<&mut Pictures> {
        self.pictures.get_or_insert_with(|| {
            map(EMOJI).and_then(Pictures::new).or_else(|| {
                let said = std::process::Command::new("fc-match").args(["-f", "%{file}", "emoji"]).output().ok()?;
                Pictures::new(map(&String::from_utf8_lossy(&said.stdout))?)
            })
        }).as_mut()
    }

    /// A line icon of the desktop; `filled` for one whose inside counts (play).
    pub fn glyph(&mut self, name: &str, size: f32) -> Rc<Mask> {
        let key = format!("\u{1}{name}\u{1}{size}");
        if let Some(mask) = self.known.get(&key) {
            return mask.clone();
        }
        let side = size.ceil() as usize + 2;
        let mut picture = Cover::new(side as u32, side as u32).expect("a size");
        if let Some(path) = svg::shape(name) {
            let scale = size / 24.0;
            let place = Transform::from_row(scale, 0.0, 0.0, scale, 1.0, 1.0);
            let line = Stroke { width: 2.0, line_cap: LineCap::Round, line_join: LineJoin::Round, ..Stroke::default() };
            let mut paint = Paint::default();
            paint.set_color_rgba8(255, 255, 255, 255);
            paint.anti_alias = true;
            let mut pixels = Pixmap::new(side as u32, side as u32).expect("a size");
            pixels.stroke_path(&path, &paint, &line, place, None);
            if matches!(name, "play" | "pause" | "skip-back" | "skip-forward" | "circle-dot" | "square") {
                pixels.fill_path(&path, &paint, FillRule::Winding, place, None);
            }
            picture = Cover::from_pixmap(pixels.as_ref(), tiny_skia::MaskType::Alpha);
        }
        self.keep(key, Mask { width: side, height: side, left: -1, top: -1, cover: picture.data().to_vec(), advance: size })
    }

    /// One line. Longer than `most`, it goes out of sight at its end as everything in dynOS does: less sharp and less light
    /// towards the edge (look/EdgeFade.js). `even`: all digits as wide as the widest, so that a clock stands still.
    pub fn text(&mut self, text: &str, size: f32, most: Option<f32>, even: bool) -> Rc<Mask> {
        let key = format!("{text}\u{1}{size}{even}{}", most.map_or(0, |m| m as i32));
        if let Some(mask) = self.known.get(&key) {
            return mask.clone();
        }
        self.other_for(text);
        let scale = PxScale::from(size * self.font.height_unscaled() / self.font.units_per_em().unwrap_or(2048.0));
        let digit = if even { "0123456789".chars().map(|c| self.font.as_scaled(scale).h_advance(self.font.glyph_id(c))).fold(0.0, f32::max) } else { 0.0 };
        let (mut x, mut parts) = (0.0f32, Vec::new());
        for c in text.chars() {
            let own = self.font.glyph_id(c);
            let (font, id, scale) = match (&self.other, own.0) {
                (Some(other), 0) if other.glyph_id(c).0 != 0 => (other, other.glyph_id(c), PxScale::from(size * other.height_unscaled() / other.units_per_em().unwrap_or(1000.0))),
                _ => (&self.font, own, scale),
            };
            let wide = font.as_scaled(scale).h_advance(id);
            let step = if even && c.is_ascii_digit() { digit } else { wide };
            if let Some(line) = font.outline_glyph(id.with_scale_and_position(scale, point(x + (step - wide) / 2.0, 0.0))) {
                parts.push(line);
            }
            x += step;
            if most.is_some_and(|m| x > m * 1.4 + 100.0) {
                break;
            }
        }
        let cut = most.filter(|m| x > *m + 1.0);
        // From well above the line to well below it; there is room for the blur on the right.
        let (up, down) = ((size * 1.1).ceil() as i32, (size * 0.4).ceil() as i32);
        let (width, height) = ((x.ceil() as usize + 4).max(1), (up + down) as usize);
        let mut cover = vec![0u8; width * height];
        for part in parts {
            let bounds = part.px_bounds();
            part.draw(|gx, gy, c| {
                let (px, py) = (bounds.min.x as i32 + gx as i32 + 2, bounds.min.y as i32 + gy as i32 + up);
                if px >= 0 && (px as usize) < width && py >= 0 && (py as usize) < height {
                    let i = py as usize * width + px as usize;
                    cover[i] = cover[i].saturating_add((c * 255.0) as u8);
                }
            });
        }
        let mut mask = Mask { width, height, left: -2, top: -up, cover, advance: x };
        if let Some(most) = cut {
            mask = faded(mask, most);
        }
        self.keep(key, mask)
    }

    pub fn wide(&mut self, text: &str, size: f32, even: bool) -> f32 {
        self.text(text, size, None, even).advance
    }

    /// Letters that Inter does not have are looked for once, when the first one comes.
    fn other_for(&mut self, text: &str) {
        let Some(missing) = text.chars().find(|c| !c.is_whitespace() && self.font.glyph_id(*c).0 == 0 && self.other.as_ref().is_none_or(|o| o.glyph_id(*c).0 == 0)) else { return };
        if std::mem::replace(&mut self.asked, true) && self.other.is_some() {
            return;
        }
        let said = std::process::Command::new("fc-match").args(["-f", "%{file}\n%{index}", &format!("sans-serif:charset={:x}", missing as u32)]).output();
        if let Ok(out) = said {
            let text = String::from_utf8_lossy(&out.stdout).into_owned();
            let mut lines = text.lines();
            if let (Some(file), index) = (lines.next(), lines.next().and_then(|i| i.parse::<u32>().ok()).unwrap_or(0)) {
                self.other = open(file, index & 0xffff);
            }
        }
    }

    fn keep(&mut self, key: String, mask: Mask) -> Rc<Mask> {
        if self.known.len() > 200 {
            self.known.clear();
        }
        let mask = Rc::new(mask);
        self.known.insert(key, mask.clone());
        mask
    }
}

/// look/EdgeFade.js: the edge is a sixth of the view, 36 logical pixels at most; there the picture is spread with a normal
/// distribution that grows to a sixth of the edge, and 4 % of its light is left.
fn faded(mask: Mask, most: f32) -> Mask {
    const LONGEST: f32 = 36.0 * lay::DOTS;
    const DIM: f32 = 0.96;
    const FROST: f32 = 3.2;
    let edge = (most / 6.0).min(LONGEST);
    let width = most.ceil() as usize + 2;
    let start = most - edge;
    let at = |x: i32, y: i32| -> f32 { if x < 0 || y < 0 || x >= mask.width as i32 || y >= mask.height as i32 { 0.0 } else { f32::from(mask.cover[y as usize * mask.width + x as usize]) } };
    let deep = |x: usize| ((x as f32 - 2.0 - start) / edge).clamp(0.0, 1.0);
    let bell = |sigma: f32| -> Vec<f32> {
        let reach = (sigma * 3.0).ceil() as i32;
        let all: Vec<f32> = (-reach..=reach).map(|i| if sigma < 0.05 { if i == 0 { 1.0 } else { 0.0 } } else { (-0.5 * (i as f32 / sigma).powi(2)).exp() }).collect();
        let sum: f32 = all.iter().sum();
        all.iter().map(|w| w / sum).collect()
    };
    let mut across = vec![0f32; width * mask.height];
    for x in 0..width {
        let weights = bell(edge / 6.0 * deep(x));
        let reach = weights.len() as i32 / 2;
        for y in 0..mask.height {
            across[y * width + x] = weights.iter().enumerate().map(|(i, w)| w * at(x as i32 + i as i32 - reach, y as i32)).sum();
        }
    }
    let mut cover = vec![0u8; width * mask.height];
    for x in 0..width {
        let u = deep(x);
        let weights = bell(edge / 6.0 * u);
        let reach = weights.len() as i32 / 2;
        let light = 1.0 - DIM * (1.0 - (-FROST * u * u).exp()) / (1.0 - (-FROST).exp());
        for y in 0..mask.height {
            let sum: f32 = weights.iter().enumerate().map(|(i, w)| {
                let row = y as i32 + i as i32 - reach;
                if row < 0 || row >= mask.height as i32 { 0.0 } else { w * across[row as usize * width + x] }
            }).sum();
            cover[y * width + x] = (sum * light).round() as u8;
        }
    }
    Mask { width, height: mask.height, left: mask.left, top: mask.top, cover, advance: most }
}
