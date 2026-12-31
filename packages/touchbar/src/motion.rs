//! A critically damped spring, solved exactly (physics/Newton.js, ζ = 1): it never swings past its goal, it is the same at every
//! frame rate, and a new goal keeps the speed it has. Large things are slow and small ones quick, by the root of their size.

const METRE: f64 = 140.0; // logical pixels
const SOFTNESS: f64 = 0.36; // GLASS
const DOTS: f64 = 2.0; // of the panel for one logical pixel

/// `size` in pixels of the panel.
pub fn omega(size: f64) -> f64 {
    std::f64::consts::TAU / (SOFTNESS * (size.max(1.0) / DOTS / (9.80665 * METRE)).sqrt())
}

#[derive(Clone, Copy, Debug)]
pub struct Spring {
    pub goal: f64,
    away: f64,
    speed: f64,
    since: f64,
    omega: f64,
    /// Nearer than this is there.
    fine: f64,
}

impl Spring {
    pub fn at(value: f64, size: f64, fine: f64) -> Self {
        Self { goal: value, away: 0.0, speed: 0.0, since: 0.0, omega: omega(size), fine }
    }

    fn state(&self, now: f64) -> (f64, f64) {
        if self.away == 0.0 && self.speed == 0.0 {
            return (0.0, 0.0);
        }
        let t = (now - self.since).max(0.0);
        let (e, b) = ((-self.omega * t).exp(), self.speed + self.omega * self.away);
        (e * (self.away + b * t), e * (b - self.omega * (self.away + b * t)))
    }

    pub fn value(&self, now: f64) -> f64 {
        let away = self.state(now).0;
        if self.still(now) { self.goal } else { self.goal + away }
    }

    pub fn to(&mut self, goal: f64, now: f64) {
        if goal == self.goal {
            return;
        }
        let (away, speed) = self.state(now);
        self.away = self.goal + away - goal;
        self.speed = speed;
        self.since = now;
        self.goal = goal;
    }

    /// At once: under a finger nothing lags.
    pub fn put(&mut self, value: f64) {
        (self.goal, self.away, self.speed) = (value, 0.0, 0.0);
    }

    pub fn still(&self, now: f64) -> bool {
        let (away, speed) = self.state(now);
        away.abs() < self.fine && speed.abs() < self.fine * self.omega
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn never_past_its_goal() {
        let mut s = Spring::at(0.0, 72.0, 0.01);
        s.to(100.0, 0.0);
        let mut before = 0.0;
        for i in 0..400 {
            let v = s.value(i as f64 / 1000.0);
            assert!((before..=100.0).contains(&v), "{v} after {before}");
            before = v;
        }
        assert_eq!(before, 100.0);
    }

    #[test]
    fn a_new_goal_keeps_place_and_speed() {
        let mut s = Spring::at(0.0, 600.0, 0.01);
        s.to(100.0, 0.0);
        let (a, b) = (s.value(0.049), s.value(0.05));
        s.to(-50.0, 0.05);
        assert!((s.value(0.05) - b).abs() < 1e-9);
        assert!(((s.value(0.051) - b) - (b - a)).abs() < 1.0, "it goes on as it went");
    }

    #[test]
    fn large_is_slower() {
        assert!(omega(72.0) > 2.0 * omega(1400.0));
    }
}
