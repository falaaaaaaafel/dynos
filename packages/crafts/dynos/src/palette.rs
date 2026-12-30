//! The colours of dynOS for the apps that keep colours of their own (Tensor, Parallax, Momentum, Kinetic). The others take
//! the same ones from the theme file `theme/dynos.json`. The values are those of the kit (`Look.qml`) laid over its paper,
//! because these apps want opaque colours.

use std::sync::Mutex;

use crate::look::{self, Rgb};

/// Every colour is opaque. The names are those of the kit.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Palette {
    pub dark: bool,
    /// What the user writes on: fields, lists.
    pub paper: Rgb,
    /// Behind everything.
    pub desk: Rgb,
    /// Panels beside the work.
    pub side: Rgb,
    /// Menus and dialogs.
    pub sheet: Rgb,
    /// Around a page, a slide or a picture.
    pub canvas: Rgb,
    /// Lines between things.
    pub line: Rgb,
    /// The edge of a field or a control.
    pub edge: Rgb,
    /// A control at rest.
    pub control: Rgb,
    pub hover: Rgb,
    pub pressed: Rgb,
    /// A chosen row that does not carry the accent.
    pub selected: Rgb,
    pub ink: Rgb,
    pub quiet: Rgb,
    pub faint: Rgb,
    /// Text that cannot be used now.
    pub off: Rgb,
    /// The user's accent as a fill.
    pub accent: Rgb,
    pub accent_hover: Rgb,
    /// The accent as text or as a thin mark, moved until it can be read on every surface above.
    pub accent_ink: Rgb,
    /// A chosen row that carries the accent; `ink` can be read on it.
    pub accent_soft: Rgb,
    /// Text on `accent`.
    pub on_accent: Rgb,
    /// The accent for the apps that have one colour for buttons, marks and lines alike: the user's own while it stands out
    /// from paper and panels, else `accent_ink`.
    pub mark: Rgb,
    /// Text on `mark`.
    pub on_mark: Rgb,
}

const WHITE: Rgb = Rgb(0xff, 0xff, 0xff);
const BLACK: Rgb = Rgb(0, 0, 0);
const INK: Rgb = Rgb(0x1d, 0x1d, 0x1f);

/// The colours for dark or light with the user's accent. Apps ask for them for every control they draw, so the last ones
/// are kept.
pub fn palette(dark: bool) -> Palette {
    static LAST: Mutex<[Option<Palette>; 2]> = Mutex::new([None; 2]);
    let accent = look::accent().unwrap_or(look::BLUE);
    let mut last = LAST.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    let kept = &mut last[usize::from(dark)];
    match kept {
        Some(palette) if palette.accent == accent => *palette,
        _ => *kept.insert(with_accent(dark, accent)),
    }
}

/// The colours for dark or light with `accent`.
pub fn with_accent(dark: bool, accent: Rgb) -> Palette {
    let base = if dark {
        Palette {
            dark,
            paper: Rgb(0x1e, 0x1e, 0x20),
            desk: Rgb(0x23, 0x23, 0x26),
            side: Rgb(0x29, 0x29, 0x2c),
            sheet: Rgb(0x2c, 0x2c, 0x2f),
            canvas: Rgb(0x1e, 0x1e, 0x20),
            line: Rgb(0x3a, 0x3a, 0x3e),
            edge: Rgb(0x6e, 0x6e, 0x73),
            control: Rgb(0x35, 0x35, 0x39),
            hover: Rgb(0x3e, 0x3e, 0x41),
            pressed: Rgb(0x47, 0x47, 0x4b),
            selected: Rgb(0x3e, 0x3e, 0x41),
            ink: Rgb(0xf5, 0xf5, 0xf7),
            quiet: Rgb(0xc7, 0xc7, 0xcc),
            faint: Rgb(0xb8, 0xb8, 0xbe),
            off: Rgb(0x7c, 0x7c, 0x82),
            accent,
            accent_hover: accent,
            accent_ink: accent,
            accent_soft: accent,
            on_accent: WHITE,
            mark: accent,
            on_mark: WHITE,
        }
    } else {
        Palette {
            dark,
            paper: WHITE,
            desk: Rgb(0xf5, 0xf5, 0xf7),
            side: Rgb(0xf2, 0xf2, 0xf5),
            sheet: Rgb(0xfb, 0xfb, 0xfd),
            canvas: Rgb(0xe9, 0xe9, 0xed),
            line: Rgb(0xdc, 0xdc, 0xe0),
            edge: Rgb(0xb8, 0xb8, 0xbd),
            control: Rgb(0xe9, 0xe9, 0xed),
            hover: Rgb(0xe4, 0xe4, 0xe8),
            pressed: Rgb(0xd3, 0xd3, 0xd8),
            selected: Rgb(0xdc, 0xdc, 0xe1),
            ink: INK,
            quiet: Rgb(0x48, 0x48, 0x4d),
            faint: Rgb(0x56, 0x56, 0x5c),
            off: Rgb(0x9a, 0x9a, 0xa0),
            accent,
            accent_hover: accent,
            accent_ink: accent,
            accent_soft: accent,
            on_accent: WHITE,
            mark: accent,
            on_mark: WHITE,
        }
    };
    let away = if dark { WHITE } else { BLACK };
    let mut ink = accent;
    let grounds = [base.paper, base.desk, base.side, base.sheet, base.canvas, base.hover];
    for step in 1..=20 {
        if grounds.iter().all(|&ground| contrast(ink, ground) >= 4.5) {
            break;
        }
        ink = mix(accent, away, f64::from(step) / 20.0);
    }
    let mark = if grounds[..4].iter().all(|&ground| contrast(accent, ground) >= 3.0) { accent } else { ink };
    Palette {
        mark,
        on_mark: on(mark),
        accent_hover: mix(accent, away, 0.12),
        accent_ink: ink,
        accent_soft: mix(base.side, accent, if dark { 0.30 } else { 0.22 }),
        on_accent: on(accent),
        ..base
    }
}

/// Text on `fill`: white as in the kit, and dark on the light accents (yellow, green), where white would vanish.
fn on(fill: Rgb) -> Rgb {
    if contrast(WHITE, fill) >= 3.0 { WHITE } else { INK }
}

/// `a` with the part `t` of `b`.
pub fn mix(a: Rgb, b: Rgb, t: f64) -> Rgb {
    let part = |a: u8, b: u8| (f64::from(a) + (f64::from(b) - f64::from(a)) * t).round() as u8;
    Rgb(part(a.0, b.0), part(a.1, b.1), part(a.2, b.2))
}

fn luminance(c: Rgb) -> f64 {
    let linear = |v: u8| {
        let v = f64::from(v) / 255.0;
        if v <= 0.040_45 { v / 12.92 } else { ((v + 0.055) / 1.055).powf(2.4) }
    };
    0.2126 * linear(c.0) + 0.7152 * linear(c.1) + 0.0722 * linear(c.2)
}

/// The contrast of WCAG 2, 1 to 21.
pub fn contrast(a: Rgb, b: Rgb) -> f64 {
    let (a, b) = (luminance(a), luminance(b));
    (a.max(b) + 0.05) / (a.min(b) + 0.05)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The accents the settings of dynOS offer.
    const ACCENTS: [&str; 9] = ["#0a84ff", "#30b0c7", "#34c759", "#ffcc00", "#ff9500", "#ff3b30", "#ff2d55", "#af52de", "#8e8e93"];

    #[test]
    fn text_can_be_read_everywhere_with_every_accent() {
        for (dark, accent) in ACCENTS.iter().flat_map(|accent| [(true, accent), (false, accent)]) {
            let p = with_accent(dark, Rgb::parse(accent).unwrap());
            let grounds = [p.paper, p.desk, p.side, p.sheet, p.canvas, p.control, p.hover, p.pressed, p.selected];
            for ground in grounds {
                for ink in [p.ink, p.quiet, p.faint] {
                    assert!(contrast(ink, ground) >= 4.5, "{accent} dark {dark}: {ink:?} on {ground:?} is {:.2}", contrast(ink, ground));
                }
            }
            for ground in [p.paper, p.desk, p.side, p.sheet, p.canvas, p.hover] {
                assert!(contrast(p.accent_ink, ground) >= 4.5, "{accent} dark {dark}: the accent as text on {ground:?}");
            }
            for ground in [p.paper, p.desk, p.side, p.sheet] {
                assert!(contrast(p.mark, ground) >= 3.0, "{accent} dark {dark}: a mark on {ground:?}");
            }
            assert!(contrast(p.ink, p.accent_soft) >= 4.5, "{accent} dark {dark}: ink on a chosen row");
            assert!(contrast(p.on_accent, p.accent) >= 3.0, "{accent} dark {dark}: text on the accent");
            assert!(contrast(p.on_mark, p.mark) >= 3.0, "{accent} dark {dark}: text on a mark");
        }
    }

    #[test]
    fn mixing_goes_from_one_colour_to_the_other() {
        let (a, b) = (Rgb(0, 100, 255), Rgb(255, 0, 255));
        assert_eq!((mix(a, b, 0.0), mix(a, b, 1.0), mix(a, b, 0.5)), (a, b, Rgb(128, 50, 255)));
        assert!((contrast(WHITE, BLACK) - 21.0).abs() < 1e-9);
    }
}
