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

/// A row that is longer than its room: it follows the finger, slides on when it is let go, and comes back from beyond its ends.
#[derive(Debug)]
pub struct Roll {
    at: Spring,
    /// Where, how fast and when it was let go.
    slide: Option<(f64, f64, f64)>,
    pub most: f64,
    marks: Vec<(f64, f64)>,
}

/// A slide is the one of the desktop (Newton.js, slideOf), but on thicker oil: this row is a hundred times as long as its room.
const PUSH: f64 = 0.35 * 9.80665 * METRE * DOTS;
const FILM: f64 = 0.5;
const FASTEST: f64 = 12000.0;
/// Beyond an end it follows less and less.
const GIVES: f64 = 60.0 * DOTS;

fn slide_ends(speed: f64) -> f64 {
    FILM * (1.0 + speed.abs() / (PUSH * FILM)).ln()
}
fn slid(speed: f64, t: f64) -> f64 {
    let t = t.clamp(0.0, slide_ends(speed));
    speed.signum() * ((speed.abs() + PUSH * FILM) * FILM * (1.0 - (-t / FILM).exp()) - PUSH * FILM * t)
}

impl Roll {
    pub fn new(most: f64) -> Self {
        Self { at: Spring::at(0.0, 640.0, 0.25), slide: None, most: most.max(0.0), marks: vec![] }
    }
    pub fn value(&self, now: f64) -> f64 {
        match self.slide {
            Some((from, speed, since)) => (from + slid(speed, now - since)).clamp(0.0, self.most),
            None => self.at.value(now),
        }
    }
    pub fn still(&self, now: f64) -> bool {
        self.slide.map_or_else(|| self.at.still(now), |(_, speed, since)| now - since >= slide_ends(speed))
    }
    /// Before each picture: a slide that comes to an end of the row gives the rest of its speed to the spring there.
    pub fn tick(&mut self, now: f64) {
        let Some((from, speed, since)) = self.slide else { return };
        let (t, at) = (now - since, from + slid(speed, now - since));
        if at < 0.0 || at > self.most {
            let left = speed.signum() * ((speed.abs() + PUSH * FILM) * (-t / FILM).exp() - PUSH * FILM).max(0.0);
            self.slide = None;
            self.at.goal = if at < 0.0 { 0.0 } else { self.most };
            (self.at.away, self.at.speed, self.at.since) = (0.0, left.clamp(-5000.0, 5000.0), now);
        } else if t >= slide_ends(speed) {
            self.slide = None;
            self.at.put(at);
        }
    }
    /// A finger is on it. It was still: only then that finger can mean what lies there.
    pub fn hold(&mut self, x: f64, now: f64) -> bool {
        let still = self.still(now);
        let at = self.value(now);
        self.slide = None;
        self.at.put(at);
        self.marks = vec![(now, x)];
        still
    }
    pub fn follow(&mut self, x: f64, now: f64) {
        let Some(&(_, last)) = self.marks.last() else { return };
        let (at, by) = (self.at.goal, last - x);
        let out = (-at).max(at - self.most).max(0.0);
        self.at.put(at + if out > 0.0 && (at < 0.0) == (by < 0.0) { by / (1.0 + out / GIVES).powi(2) } else { by });
        self.marks.push((now, x));
        self.marks.retain(|(t, _)| now - t < 0.1);
    }
    pub fn let_go(&mut self, now: f64) {
        self.marks.retain(|(t, _)| now - t < 0.1);
        let speed = match (self.marks.first(), self.marks.last()) {
            (Some(a), Some(b)) if b.0 > a.0 => ((a.1 - b.1) / (now - a.0).max(0.016)).clamp(-FASTEST, FASTEST),
            _ => 0.0,
        };
        self.marks.clear();
        let at = self.at.goal;
        if at < 0.0 || at > self.most {
            self.at.to(at.clamp(0.0, self.most), now);
        } else if speed.abs() > 80.0 {
            self.slide = Some((at, speed, now));
        }
    }
    /// To a place. What lies far away comes in from beside: nobody sees the way there.
    pub fn go(&mut self, to: f64, room: f64, now: f64) {
        let (at, to) = (self.value(now), to.clamp(0.0, self.most));
        self.slide = None;
        self.at.put(at.clamp(to - room, to + room));
        self.at.to(to, now);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn flick(r: &mut Roll, by: f64, now: f64) -> f64 {
        r.hold(1000.0, now);
        for i in 1..=6 {
            r.follow(1000.0 - by * f64::from(i) / 6.0, now + f64::from(i) * 0.016);
        }
        r.let_go(now + 0.096);
        now + 0.096
    }

    #[test]
    fn it_slides_on_slower_and_slower_and_stops() {
        let mut r = Roll::new(100_000.0);
        let start = flick(&mut r, 300.0, 1.0);
        assert!((r.value(start) - 300.0).abs() < 1e-6, "under the finger 1:1");
        let (mut now, mut before, mut step) = (start, r.value(start), f64::INFINITY);
        while !r.still(now) {
            now += 1.0 / 60.0;
            r.tick(now);
            let v = r.value(now);
            assert!(v >= before && v - before <= step + 1e-6, "{v} after {before}");
            (step, before) = (v - before, v);
        }
        assert!(before > 1000.0 && now - start < 2.5, "{before} after {:.2} s", now - start);
        assert_eq!(r.value(now + 9.0), before);
        assert!(r.hold(0.0, now + 9.0));
    }

    #[test]
    fn a_finger_stops_it_and_an_end_takes_it_back() {
        let mut r = Roll::new(700.0);
        let now = flick(&mut r, 300.0, 1.0);
        assert!(!r.hold(0.0, now + 0.05), "it was on its way");
        r.let_go(now + 0.05);
        assert!(r.still(now + 0.06));
        let mut now = flick(&mut r, 400.0, 3.0);
        let mut most = 0f64;
        while !r.still(now) && now < 9.0 {
            now += 1.0 / 60.0;
            r.tick(now);
            most = most.max(r.value(now));
        }
        assert!(most < 900.0 && now < 5.0 && r.value(now) == 700.0, "{most} {now} {}", r.value(now));
        r.hold(0.0, 10.0);
        r.follow(2000.0, 10.1);
        r.follow(2400.0, 10.2);
        assert!(r.value(10.2) < 0.0);
        r.let_go(10.5);
        assert_eq!(r.value(12.0), 0.0);
    }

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
