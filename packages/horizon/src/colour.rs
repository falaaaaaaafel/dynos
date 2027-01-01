//! #ff8800, rgb(255, 136, 0), hsl(32 100% 50%): the same colour in the other ways to write it.

pub struct Colour { pub hex: String, pub rgb: String, pub hsl: String }

pub fn colour(text: &str) -> Option<Colour> {
    let text = text.trim().to_lowercase();
    let (r, g, b) = if let Some(hex) = text.strip_prefix('#') {
        if !hex.is_ascii() { return None }
        let two = |i: usize| u8::from_str_radix(hex.get(i..i + 2)?, 16).ok();
        let one = |i: usize| u8::from_str_radix(hex.get(i..i + 1)?, 16).ok().map(|v| v * 17);
        match hex.len() { 3 => (one(0)?, one(1)?, one(2)?), 6 | 8 => (two(0)?, two(2)?, two(4)?), _ => return None }
    } else {
        let (name, rest) = text.split_once('(')?;
        let n: Vec<f64> = rest.trim_end_matches(')').split(|c: char| matches!(c, ',' | ' ' | '/')).filter(|p| !p.is_empty()).map(|p| p.trim_end_matches('%').trim_end_matches("deg").parse().ok()).collect::<Option<_>>()?;
        if n.len() < 3 { return None }
        match name.trim() {
            "rgb" | "rgba" if n[..3].iter().all(|v| (0.0..=255.0).contains(v)) => (n[0] as u8, n[1] as u8, n[2] as u8),
            "hsl" | "hsla" if n[1] <= 100.0 && n[2] <= 100.0 && n[1] >= 0.0 && n[2] >= 0.0 => {
                let (h, s, l) = (n[0].rem_euclid(360.0), n[1] / 100.0, n[2] / 100.0);
                let f = |k: f64| { let k = (k + h / 30.0) % 12.0; ((l - s * l.min(1.0 - l) * (k - 3.0).min(9.0 - k).clamp(-1.0, 1.0)) * 255.0).round() as u8 };
                (f(0.0), f(8.0), f(4.0))
            }
            _ => return None,
        }
    };
    let (x, y, z) = (f64::from(r) / 255.0, f64::from(g) / 255.0, f64::from(b) / 255.0);
    let (hi, lo) = (x.max(y).max(z), x.min(y).min(z));
    let (l, d) = ((hi + lo) / 2.0, hi - lo);
    let s = if d == 0.0 { 0.0 } else { d / (1.0 - (2.0 * l - 1.0).abs()) };
    let h = if d == 0.0 { 0.0 } else if hi == x { ((y - z) / d).rem_euclid(6.0) } else if hi == y { (z - x) / d + 2.0 } else { (x - y) / d + 4.0 } * 60.0;
    Some(Colour { hex: format!("#{r:02X}{g:02X}{b:02X}"), rgb: format!("rgb({r}, {g}, {b})"), hsl: format!("hsl({}, {}%, {}%)", h.round(), (s * 100.0).round(), (l * 100.0).round()) })
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn ways_to_write_it() {
        let c = colour("#ff8800").unwrap(); assert_eq!((c.rgb.as_str(), c.hsl.as_str()), ("rgb(255, 136, 0)", "hsl(32, 100%, 50%)"));
        assert_eq!(colour("#f80").unwrap().hex, "#FF8800"); assert_eq!(colour("rgb(255,136,0)").unwrap().hex, "#FF8800"); assert_eq!(colour("hsl(32, 100%, 50%)").unwrap().hex, "#FF8800");
        for text in ["#", "#12", "#xyzxyz", "rgb(", "rgb(300,0,0)", "#é00", "hsl(1)"] { assert!(colour(text).is_none(), "{text}") }
    }
}
