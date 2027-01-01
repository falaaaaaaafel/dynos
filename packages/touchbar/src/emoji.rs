//! The emoji of the bar: which there are and in what order, the ones that were used last, and their pictures. They come out of the
//! font for emoji as it is: small PNGs (CBDT), and a table that says which letters together are one picture (GSUB).

use std::{collections::HashMap, io::Write, os::unix::fs::OpenOptionsExt, path::{Path, PathBuf}, rc::Rc};

use ttf_parser::{Face, GlyphId, RasterImageFormat, gsub::SubstitutionSubtable, opentype_layout::LayoutTable};

use crate::lay::{APART, NEAR, TALL};

/// Written by emoji.py: one group a line.
const ALL: &str = include_str!("emoji.txt");
/// About as many as are in sight at once.
pub const RECENT: usize = 16;
/// From one to the next, and how high the picture is.
pub const CELL: f32 = TALL + NEAR;
pub const HIGH: usize = 42;
/// More than are in sight on any bar.
const KEPT: usize = 48;

/// The row: each with its picture in the font, and where the groups begin. Those used last are the first group.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Row {
    pub all: Vec<(u16, &'static str)>,
    pub starts: Vec<usize>,
}

impl Row {
    /// Where the cell begins in the whole row. Two groups stand apart.
    pub fn place(&self, i: usize) -> f32 {
        i as f32 * CELL + self.starts.iter().filter(|s| **s > 0 && **s <= i).count() as f32 * APART
    }
    pub fn long(&self) -> f32 {
        self.all.len().checked_sub(1).map_or(0.0, |last| self.place(last) + CELL)
    }
    /// The first that ends after `x`.
    pub fn from(&self, x: f32) -> usize {
        let (mut low, mut high) = (0, self.all.len());
        while low < high {
            let middle = (low + high) / 2;
            if self.place(middle) + CELL <= x { low = middle + 1 } else { high = middle }
        }
        low
    }
    /// The one at `x`; none between two groups.
    pub fn at(&self, x: f32) -> Option<usize> {
        let i = self.from(x);
        (i < self.all.len() && x >= self.place(i)).then_some(i)
    }
}

// ---- used last ----

pub fn file() -> PathBuf {
    std::env::var_os("XDG_STATE_HOME").filter(|p| !p.is_empty()).map_or_else(|| PathBuf::from(std::env::var_os("HOME").unwrap_or_default()).join(".local/state"), PathBuf::from).join("dynos/touchbar-emoji.json")
}

/// Only what is in the list: what is read here is typed later.
pub fn recent(file: &Path) -> Vec<&'static str> {
    let said: Vec<String> = std::fs::read_to_string(file).ok().and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default();
    let mut all: Vec<&'static str> = vec![];
    for one in said.iter().filter_map(|s| ALL.split_whitespace().find(|e| e == s)) {
        if all.len() < RECENT && !all.contains(&one) {
            all.push(one);
        }
    }
    all
}

/// Whole or not at all, and for nobody else to read.
pub fn used(file: &Path, one: &'static str) -> std::io::Result<()> {
    let mut all = recent(file);
    all.retain(|e| *e != one);
    all.insert(0, one);
    all.truncate(RECENT);
    if let Some(folder) = file.parent() {
        std::fs::create_dir_all(folder)?;
    }
    let new = file.with_extension("new");
    let _ = std::fs::remove_file(&new);
    std::fs::OpenOptions::new().write(true).create_new(true).mode(0o600).open(&new)?.write_all(serde_json::to_string(&all)?.as_bytes())?;
    std::fs::rename(new, file)
}

// ---- pictures ----

/// Its colours are multiplied with how much they cover.
pub struct Picture {
    pub width: usize,
    pub height: usize,
    pub pixels: Vec<[u8; 4]>,
}

pub struct Pictures {
    face: Face<'static>,
    known: HashMap<u16, Option<Rc<Picture>>>,
}

impl Pictures {
    pub fn new(font: &'static [u8]) -> Option<Self> {
        let face = Face::parse(font, 0).ok()?;
        face.tables().cbdt?;
        Some(Self { face, known: HashMap::new() })
    }

    /// The row with what this font has a picture of; an older font has fewer.
    pub fn row(&self, recent: &[&'static str]) -> Row {
        let mut row = Row::default();
        for group in std::iter::once(recent.to_vec()).chain(ALL.lines().map(|l| l.split_whitespace().collect())) {
            let start = row.all.len();
            row.all.extend(group.into_iter().filter_map(|e| Some((self.glyph(e)?, e))));
            if row.all.len() > start {
                row.starts.push(start);
            }
        }
        row
    }

    /// Several letters are one picture: a flag, a family. "Show it as a picture" (U+FE0F) is not in the font, and true of all here.
    fn glyph(&self, emoji: &str) -> Option<u16> {
        let mut all: Vec<GlyphId> = emoji.chars().filter(|c| *c != '\u{fe0f}').map(|c| self.face.glyph_index(c)).collect::<Option<_>>()?;
        if all.len() > 1 {
            let table = self.face.tables().gsub?;
            for at in lookups(&table) {
                join(&table, at, &mut all);
                if all.len() == 1 {
                    break;
                }
            }
        }
        let [one] = all[..] else { return None };
        (one.0 != 0).then_some(one.0)
    }

    pub fn picture(&mut self, glyph: u16) -> Option<Rc<Picture>> {
        if let Some(known) = self.known.get(&glyph) {
            return known.clone();
        }
        if self.known.len() >= KEPT {
            self.known.clear();
        }
        let made = self.face.glyph_raster_image(GlyphId(glyph), u16::MAX).filter(|i| i.format == RasterImageFormat::PNG).and_then(|i| png(i.data)).map(|p| Rc::new(smaller(&p, HIGH)));
        self.known.insert(glyph, made.clone());
        made
    }

    /// The page is closed.
    pub fn forget(&mut self) {
        self.known = HashMap::new();
    }
}

/// What the font always does with its letters (ccmp), in its order.
fn lookups(table: &LayoutTable) -> Vec<u16> {
    let mut all: Vec<u16> = table.features.into_iter().filter(|f| f.tag == ttf_parser::Tag::from_bytes(b"ccmp")).flat_map(|f| f.lookup_indices.into_iter()).collect();
    all.sort_unstable();
    all.dedup();
    all
}

fn join(table: &LayoutTable, at: u16, all: &mut Vec<GlyphId>) {
    let Some(lookup) = table.lookups.get(at) else { return };
    for part in lookup.subtables.into_iter::<SubstitutionSubtable>() {
        let SubstitutionSubtable::Ligature(part) = part else { continue };
        let mut i = 0;
        while i < all.len() {
            let set = part.coverage.get(all[i]).and_then(|c| part.ligature_sets.get(c));
            let fits = set.and_then(|s| s.into_iter().find(|l| all.len() - i > usize::from(l.components.len()) && l.components.into_iter().zip(&all[i + 1..]).all(|(a, b)| a == *b)));
            if let Some(l) = fits {
                all.splice(i..=i + usize::from(l.components.len()), [l.glyph]);
            }
            i += 1;
        }
    }
}

/// As much of PNG as the font has: a palette or four channels, not interlaced. The checksums are not looked at.
fn png(data: &[u8]) -> Option<Picture> {
    let word = |at: usize| Some(u32::from_be_bytes(data.get(at..at + 4)?.try_into().ok()?) as usize);
    let (width, height, depth, kind) = (word(16)?, word(20)?, usize::from(*data.get(24)?), *data.get(25)?);
    if data.get(12..16)? != b"IHDR" || width == 0 || height == 0 || width > 512 || height > 512 || *data.get(28)? != 0 || !matches!((kind, depth), (3, 1 | 2 | 4 | 8) | (6, 8)) {
        return None;
    }
    let (mut at, mut colours, mut clear, mut packed) = (8, &[][..], &[][..], vec![]);
    while let Some(long) = word(at) {
        let body = data.get(at + 8..at + 8 + long)?;
        match data.get(at + 4..at + 8)? {
            b"PLTE" => colours = body,
            b"tRNS" => clear = body,
            b"IDAT" => packed.extend_from_slice(body),
            b"IEND" => break,
            _ => {}
        }
        at += long + 12;
    }
    let step = if kind == 6 { 4 } else { 1 };
    let line = (width * depth * step).div_ceil(8);
    let mut raw = miniz_oxide::inflate::decompress_to_vec_zlib_with_limit(&packed, (line + 1) * height).ok()?;
    if raw.len() != (line + 1) * height {
        return None;
    }
    let mut above = vec![0u8; line];
    let mut pixels = Vec::with_capacity(width * height);
    for row in raw.chunks_exact_mut(line + 1) {
        let (filter, row) = row.split_first_mut()?;
        for i in 0..line {
            let (a, b, c) = (if i >= step { row[i - step] } else { 0 }, above[i], if i >= step { above[i - step] } else { 0 });
            row[i] = row[i].wrapping_add(match filter {
                0 => 0,
                1 => a,
                2 => b,
                3 => ((u16::from(a) + u16::from(b)) / 2) as u8,
                4 => {
                    let guess = i16::from(a) + i16::from(b) - i16::from(c);
                    let far = |v: u8| (guess - i16::from(v)).abs();
                    if far(a) <= far(b) && far(a) <= far(c) { a } else if far(b) <= far(c) { b } else { c }
                }
                _ => return None,
            });
        }
        above.copy_from_slice(row);
        for x in 0..width {
            let [r, g, b, a] = if kind == 6 {
                row[x * 4..x * 4 + 4].try_into().ok()?
            } else {
                let i = usize::from(row[x * depth / 8] >> (8 - depth - x * depth % 8)) & ((1 << depth) - 1);
                let c = colours.get(i * 3..i * 3 + 3)?;
                [c[0], c[1], c[2], clear.get(i).copied().unwrap_or(255)]
            };
            let of = |v: u8| ((u16::from(v) * u16::from(a) + 127) / 255) as u8;
            pixels.push([of(r), of(g), of(b), a]);
        }
    }
    Some(Picture { width, height, pixels })
}

/// Each new pixel is the mean of what it covers: no line of it is lost.
fn smaller(from: &Picture, height: usize) -> Picture {
    let scale = from.height as f32 / height as f32;
    let width = ((from.width as f32 / scale).round() as usize).max(1);
    let parts = |i: usize, most: usize, scale: f32| {
        let (a, b) = (i as f32 * scale, ((i + 1) as f32 * scale).min(most as f32));
        (a as usize..(b.ceil() as usize).min(most)).map(move |p| (p, (b.min(p as f32 + 1.0) - a.max(p as f32)).max(0.0)))
    };
    let across = from.width as f32 / width as f32;
    let mut pixels = Vec::with_capacity(width * height);
    for y in 0..height {
        for x in 0..width {
            let (mut sum, mut all) = ([0f32; 4], 0f32);
            for (py, wy) in parts(y, from.height, scale) {
                for (px, wx) in parts(x, from.width, across) {
                    let w = wx * wy;
                    all += w;
                    for (s, v) in sum.iter_mut().zip(from.pixels[py * from.width + px]) {
                        *s += w * f32::from(v);
                    }
                }
            }
            pixels.push(sum.map(|s| (s / all.max(1e-6)).round() as u8));
        }
    }
    Picture { width, height, pixels }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::paint::Signs;

    #[test]
    fn the_list_is_whole() {
        assert_eq!(ALL.lines().count(), 9);
        let all: Vec<_> = ALL.split_whitespace().collect();
        assert!(all.len() > 1800 && all[0] == "😀" && all.contains(&"🇮🇩") && all.contains(&"❤️") && all.contains(&"👍"), "{}", all.len());
        assert!(!ALL.contains('\u{1f3fd}'), "no skin tones");
        // What is typed can neither be an option of wtype nor anything but an emoji.
        assert!(all.iter().all(|e| !e.starts_with('-') && !e.chars().all(|c| c.is_ascii())));
    }

    #[test]
    fn the_last_used_come_first_and_only_emoji() {
        let place = std::env::temp_dir().join(format!("dynos-emoji-{}", std::process::id()));
        let file = place.join("dynos/touchbar-emoji.json");
        assert!(recent(&file).is_empty());
        for e in ["😀", "❤️", "🇮🇩", "😀"] {
            used(&file, ALL.split_whitespace().find(|a| *a == e).unwrap()).unwrap();
        }
        assert_eq!(recent(&file), ["😀", "🇮🇩", "❤️"]);
        use std::os::unix::fs::PermissionsExt;
        assert_eq!(std::fs::metadata(&file).unwrap().permissions().mode() & 0o777, 0o600);
        assert_eq!(std::fs::read_dir(file.parent().unwrap()).unwrap().count(), 1, "nothing is left beside it");
        for e in ALL.split_whitespace().take(40) {
            used(&file, e).unwrap();
        }
        assert_eq!(recent(&file).len(), RECENT);
        std::fs::write(&file, r#"["rm -rf","😀","-k","😀"]"#).unwrap();
        assert_eq!(recent(&file), ["😀"]);
        std::fs::write(&file, "nonsense").unwrap();
        assert!(recent(&file).is_empty());
        std::fs::remove_dir_all(place).unwrap();
    }

    #[test]
    fn places_and_back() {
        let row = Row { all: vec![(1, "a"); 9], starts: vec![0, 2, 5] };
        assert_eq!([row.place(1), row.place(2), row.place(5)], [CELL, 2.0 * CELL + APART, 5.0 * CELL + 2.0 * APART]);
        for i in 0..9 {
            assert_eq!([row.at(row.place(i)), row.at(row.place(i) + CELL - 1.0)], [Some(i); 2]);
        }
        assert_eq!([row.at(2.0 * CELL + 1.0), row.at(row.long()), row.at(-1.0)], [None; 3]);
        assert_eq!(Row::default().long(), 0.0);
    }

    #[test]
    fn every_one_has_a_picture_of_its_own() {
        let mut signs = Signs::new().expect("Inter");
        let Some(pictures) = signs.pictures() else { return eprintln!("no font for emoji here: nothing to look at") };
        let row = pictures.row(&["❤️"]);
        assert_eq!((row.all.len(), row.starts.len()), (ALL.split_whitespace().count() + 1, 10));
        let mut glyphs: Vec<u16> = row.all[1..].iter().map(|g| g.0).collect();
        glyphs.sort_unstable();
        glyphs.dedup();
        assert!(glyphs.len() * 100 > row.all.len() * 97, "{} of {}: a few flags are the same", glyphs.len(), row.all.len());
        for (glyph, name) in &row.all {
            let p = pictures.picture(*glyph).unwrap_or_else(|| panic!("{name}"));
            assert!(p.height == HIGH && p.width < CELL as usize && p.pixels.iter().any(|c| c[3] > 200), "{name}");
            assert!(p.pixels.iter().all(|c| c[..3].iter().all(|v| *v <= c[3])), "{name}");
            assert!(pictures.known.len() <= KEPT);
        }
        // A red heart is red.
        let heart = pictures.picture(row.all[0].0).unwrap();
        let c = heart.pixels[heart.width * (HIGH / 2) + heart.width / 2];
        assert!(c[0] > 180 && c[1] < 90 && c[2] < 90, "{c:?}");
        pictures.forget();
        assert!(pictures.known.is_empty());
    }

    #[test]
    fn a_broken_picture_is_none() {
        assert!(png(b"").is_none() && png(&[0; 40]).is_none());
    }
}
