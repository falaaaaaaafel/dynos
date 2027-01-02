//! The one bar of a window of dynOS that draws its own title row: the row is the title bar. It is a strip without a ground of
//! its own on the glass of the window, the three lights lie in it at the left, and everything below it is a sheet with round
//! corners. The compositor draws the glass and the lights and takes their clicks (`packages/hyprland/dynos`); the numbers here
//! are its numbers.

/// The height of the bar, in points of the screen. The middle of the lights is the middle of it.
const HEIGHT: f32 = 52.0;
/// The start of the bar that belongs to the lights.
const LIGHTS: f32 = 80.0;
/// The round corners of the sheet.
const RADIUS: f32 = 24.0;

/// The measures of the bar in the points of the app, which are larger than the screen's when its interface is enlarged.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Bar {
    /// How high the bar is.
    pub height: f32,
    /// How much of its start stays empty.
    pub lights: f32,
    /// How round the upper corners of the sheet below it are.
    pub radius: f32,
}

/// The bar of a window whose interface is enlarged by `zoom`. `None` outside of dynOS and in full screen, where there are no
/// lights and no glass.
pub fn bar(zoom: f32, full_screen: bool) -> Option<Bar> {
    (crate::here() && !full_screen).then(|| measures(zoom))
}

/// The measures of the bar of a window whose interface is enlarged by `zoom`, wherever the app runs.
pub fn measures(zoom: f32) -> Bar {
    let zoom = if zoom.is_finite() && zoom > 0.0 { zoom } else { 1.0 };
    Bar { height: HEIGHT / zoom, lights: LIGHTS / zoom, radius: RADIUS / zoom }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_bar_keeps_its_size_on_the_screen() {
        for zoom in [0.5, 1.0, 1.25, 2.0] {
            let bar = measures(zoom);
            assert_eq!((bar.height * zoom, bar.lights * zoom, bar.radius * zoom), (52.0, 80.0, 24.0));
        }
        assert_eq!(measures(0.0), measures(1.0));
    }
}
