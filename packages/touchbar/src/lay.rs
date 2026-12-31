//! The measures of the bar. They are those of the title bars (look/Corner.js): 32 times powers of the golden ratio, as whole even
//! numbers. A thing that can be touched is 52 high in the 60 of the bar, a sign 32, the room beside it 20: 72 wide together.

use std::sync::OnceLock;

pub const HEIGHT: f32 = 60.0;

static WIDTH: OnceLock<f32> = OnceLock::new();

/// How wide the bar is. The panel says it: 2170 on a Mac whose Esc is on the bar, 2008 on one with a key for it.
pub fn width() -> f32 {
    *WIDTH.get_or_init(|| std::env::var("DYNOS_BAR_WIDTH").ok().and_then(|w| w.parse().ok()).unwrap_or(2170.0))
}
/// Once, before the first picture.
pub fn is_wide(panel: usize) {
    let _ = WIDTH.set(panel as f32);
}
pub const DOTS: f32 = 2.0; // of the panel for one logical pixel

pub const TALL: f32 = 52.0; // golden(1)
pub const SIGN: f32 = 32.0; // golden(0)
pub const SIDE: f32 = 20.0; // golden(-1): beside what a button shows
pub const NEAR: f32 = 12.0; // golden(-2): from a sign to its word
pub const GAP: f32 = 8.0; // golden(-3): between two buttons, and how thick a line for a value is
pub const APART: f32 = TALL; // between two groups
pub const EDGE: f32 = (HEIGHT - TALL) / 2.0; // from the edges of the bar

pub const WORDS: f32 = 28.0; // of the letters
pub const ESC: f32 = 2.0 * TALL;

/// How a line for a value is when a finger holds it.
pub const HELD: f32 = SIDE;

/// Where the part for the app in front begins, always.
pub const START: f32 = EDGE + ESC + APART;

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn golden() {
        let of = |power: i32| 2.0 * (32.0 * ((1.0 + 5f64.sqrt()) / 2.0).powi(power) / 2.0).round() as f32;
        assert_eq!([TALL, SIGN, SIDE, NEAR, GAP], [of(1), of(0), of(-1), of(-2), of(-3)]);
    }
}
