//! The few SVG shapes of which the desktop's line icons are made (look/glyphs.js, Lucide): path, circle, rect, line.

use tiny_skia::{Path, PathBuilder};

const SHAPES: &str = include_str!(env!("DYNOS_GLYPHS"));

/// What the desktop has no icon for; the same as in the settings (assets/icons/touchbar).
const OWN: &[(&str, &str)] = &[
    ("dynio", "<path d='M2 10v3'/> <path d='M6 6v11'/> <path d='M10 3v18'/> <path d='M14 8v7'/> <path d='M18 5v13'/> <path d='M22 10v3'/>"),
    ("mission", "<rect x='2' y='4' width='9' height='7' rx='1.5'/> <rect x='14' y='4' width='8' height='7' rx='1.5'/> <rect x='6' y='14' width='12' height='7' rx='1.5'/>"),
    ("emoji", "<circle cx='12' cy='12' r='10'/> <path d='M8 14s1.5 2 4 2 4-2 4-2'/> <path d='M9 9h.01'/> <path d='M15 9h.01'/>"),
    ("underline", "<path d='M6 4v6a6 6 0 0 0 12 0V4'/> <path d='M4 20h16'/>"),
    ("keylight", "<path d='M7 15A5 5 0 0 1 17 15Z'/> <path d='M2 15h1'/> <path d='M21 15h1'/> <path d='m5 8 .7.7'/> <path d='m19 8-.7.7'/> <path d='M12 5v1'/> <path d='M5 20h14'/>"),
];

pub fn shape(name: &str) -> Option<Path> {
    if let Some((_, text)) = OWN.iter().find(|(own, _)| *own == name) {
        return read(text);
    }
    let start = SHAPES.find(&format!("\"{name}\": \""))? + name.len() + 5;
    read(SHAPES[start..].split('"').next()?)
}

fn read(text: &str) -> Option<Path> {
    let mut out = PathBuilder::new();
    for tag in text.split('<').skip(1) {
        let get = |what: &str| -> Option<&str> {
            let start = tag.find(&format!(" {what}='"))? + what.len() + 3;
            tag[start..].split('\'').next()
        };
        let number = |what: &str| get(what).and_then(|v| v.parse::<f32>().ok());
        match tag.split([' ', '/']).next()? {
            "path" => path(get("d")?, &mut out)?,
            "circle" => out.push_circle(number("cx")?, number("cy")?, number("r")?),
            "line" => {
                out.move_to(number("x1")?, number("y1")?);
                out.line_to(number("x2")?, number("y2")?);
            }
            "rect" => {
                let (x, y, w, h) = (number("x").unwrap_or(0.0), number("y").unwrap_or(0.0), number("width")?, number("height")?);
                let r = number("rx").unwrap_or(0.0).min(w / 2.0).min(h / 2.0);
                out.move_to(x + r, y);
                out.line_to(x + w - r, y);
                arc(&mut out, (x + w - r, y), r, r, 0.0, false, true, (x + w, y + r));
                out.line_to(x + w, y + h - r);
                arc(&mut out, (x + w, y + h - r), r, r, 0.0, false, true, (x + w - r, y + h));
                out.line_to(x + r, y + h);
                arc(&mut out, (x + r, y + h), r, r, 0.0, false, true, (x, y + h - r));
                out.line_to(x, y + r);
                arc(&mut out, (x, y + r), r, r, 0.0, false, true, (x + r, y));
                out.close();
            }
            // Its points are the steps of a path without the letters.
            "polyline" => path(&format!("M{}", get("points")?), &mut out)?,
            _ => return None,
        }
    }
    out.finish()
}

struct Words<'a>(&'a [u8]);

impl Words<'_> {
    fn space(&mut self) {
        while self.0.first().is_some_and(|c| c.is_ascii_whitespace() || *c == b',') {
            self.0 = &self.0[1..];
        }
    }
    fn letter(&mut self) -> Option<u8> {
        self.space();
        let c = *self.0.first()?;
        c.is_ascii_alphabetic().then(|| self.0 = &self.0[1..])?;
        Some(c)
    }
    fn flag(&mut self) -> Option<bool> {
        self.space();
        let c = *self.0.first()?;
        self.0 = &self.0[1..];
        Some(c == b'1')
    }
    fn number(&mut self) -> Option<f32> {
        self.space();
        let (mut end, mut dot) = (0, false);
        while let Some(&c) = self.0.get(end) {
            match c {
                b'-' | b'+' if end == 0 => {}
                b'.' if !dot => dot = true,
                b'0'..=b'9' => {}
                _ => break,
            }
            end += 1;
        }
        let value = std::str::from_utf8(&self.0[..end]).ok()?.parse().ok()?;
        self.0 = &self.0[end..];
        Some(value)
    }
}

fn path(d: &str, out: &mut PathBuilder) -> Option<()> {
    let mut words = Words(d.as_bytes());
    // `bend`: the last handle of the curve before, which a smooth one (S, T) mirrors.
    let (mut at, mut start, mut bend) = ((0.0f32, 0.0f32), (0.0f32, 0.0f32), None::<(f32, f32)>);
    let mut what = b'M';
    loop {
        words.space();
        if words.0.is_empty() {
            return Some(());
        }
        if let Some(c) = words.letter() {
            what = c;
        }
        let near = what.is_ascii_lowercase();
        let base = if near { at } else { (0.0, 0.0) };
        let to = |w: &mut Words| Some((base.0 + w.number()?, base.1 + w.number()?));
        let mut next = None;
        match what.to_ascii_uppercase() {
            b'M' => {
                at = to(&mut words)?;
                start = at;
                out.move_to(at.0, at.1);
                what = if near { b'l' } else { b'L' };
            }
            b'L' => {
                at = to(&mut words)?;
                out.line_to(at.0, at.1);
            }
            b'H' => {
                at.0 = words.number()? + base.0;
                out.line_to(at.0, at.1);
            }
            b'V' => {
                at.1 = words.number()? + base.1;
                out.line_to(at.0, at.1);
            }
            b'C' | b'S' => {
                let first = if what.eq_ignore_ascii_case(&b'C') { to(&mut words)? } else { bend.map_or(at, |b| (2.0 * at.0 - b.0, 2.0 * at.1 - b.1)) };
                let second = to(&mut words)?;
                at = to(&mut words)?;
                out.cubic_to(first.0, first.1, second.0, second.1, at.0, at.1);
                next = Some(second);
            }
            b'Q' | b'T' => {
                let first = if what.eq_ignore_ascii_case(&b'Q') { to(&mut words)? } else { bend.map_or(at, |b| (2.0 * at.0 - b.0, 2.0 * at.1 - b.1)) };
                at = to(&mut words)?;
                out.quad_to(first.0, first.1, at.0, at.1);
                next = Some(first);
            }
            b'A' => {
                let (rx, ry, turn) = (words.number()?, words.number()?, words.number()?);
                let (large, sweep) = (words.flag()?, words.flag()?);
                let end = to(&mut words)?;
                arc(out, at, rx, ry, turn, large, sweep, end);
                at = end;
            }
            b'Z' => {
                out.close();
                at = start;
            }
            _ => return None,
        }
        bend = next;
    }
}

/// An arc as cubics (SVG 1.1, F.6.5): each a quarter of a turn at most.
#[allow(clippy::too_many_arguments)]
fn arc(out: &mut PathBuilder, from: (f32, f32), rx: f32, ry: f32, turn: f32, large: bool, sweep: bool, to: (f32, f32)) {
    if rx == 0.0 || ry == 0.0 || from == to {
        return out.line_to(to.0, to.1);
    }
    let (sin, cos) = turn.to_radians().sin_cos();
    let (dx, dy) = ((from.0 - to.0) / 2.0, (from.1 - to.1) / 2.0);
    let (x, y) = (cos * dx + sin * dy, cos * dy - sin * dx);
    let grow = ((x / rx).powi(2) + (y / ry).powi(2)).max(1.0).sqrt();
    let (rx, ry) = (rx.abs() * grow, ry.abs() * grow);
    let under = (rx * y).powi(2) + (ry * x).powi(2);
    let k = (((rx * ry).powi(2) - under).max(0.0) / under).sqrt() * if large == sweep { -1.0 } else { 1.0 };
    let (cx, cy) = (k * rx * y / ry, -k * ry * x / rx);
    let angle = |ux: f32, uy: f32| uy.atan2(ux);
    let first = angle((x - cx) / rx, (y - cy) / ry);
    let mut all = angle((-x - cx) / rx, (-y - cy) / ry) - first;
    if sweep && all < 0.0 {
        all += std::f32::consts::TAU;
    } else if !sweep && all > 0.0 {
        all -= std::f32::consts::TAU;
    }
    let (mx, my) = (cos * cx - sin * cy + (from.0 + to.0) / 2.0, sin * cx + cos * cy + (from.1 + to.1) / 2.0);
    let steps = (all.abs() / std::f32::consts::FRAC_PI_2).ceil().max(1.0);
    let part = all / steps;
    let h = 4.0 / 3.0 * (part / 4.0).tan();
    let place = |x: f32, y: f32| (mx + cos * rx * x - sin * ry * y, my + sin * rx * x + cos * ry * y);
    for i in 0..steps as usize {
        let (a, b) = (first + part * i as f32, first + part * (i + 1) as f32);
        let ((sa, ca), (sb, cb)) = (a.sin_cos(), b.sin_cos());
        let (p, q) = (place(ca - h * sa, sa + h * ca), place(cb + h * sb, sb - h * cb));
        let end = if i + 1 == steps as usize { to } else { place(cb, sb) };
        out.cubic_to(p.0, p.1, q.0, q.1, end.0, end.1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Every icon of the desktop can be read, and stays within its 24 by 24.
    #[test]
    fn every_icon_is_read() {
        let mut count = 0;
        for line in SHAPES.lines().filter(|l| l.trim_start().starts_with('"')) {
            let name = line.trim_start()[1..].split('"').next().unwrap();
            let bounds = shape(name).unwrap_or_else(|| panic!("{name}")).bounds();
            assert!(bounds.left() >= 0.4 && bounds.top() >= 0.4 && bounds.right() <= 23.6 && bounds.bottom() <= 23.6, "{name} {bounds:?}");
            count += 1;
        }
        assert!(count > 200, "{count}");
        assert!(OWN.iter().all(|(name, _)| shape(name).is_some()));
    }
}
