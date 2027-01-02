//! "remind me tomorrow at 9 to water the plants", "ingatkan saya setiap senin jam 8 untuk rapat": the moment, how often, and what.

use crate::when::{Day, clock, day, of_day, span, there, timer};

#[derive(Debug, PartialEq)]
pub struct Remind { pub at: String, pub every: &'static str, pub what: String, pub note: String }

const DAWN: i64 = 9 * 60; // when only a day is said
const SOON: i64 = 7; // "at 5" is the afternoon, "at 7" the morning: nobody asks to be reminded at 5 in the night without saying so

#[derive(Default, Clone, Copy)]
struct Said { every: Option<&'static str>, day: Option<Day>, named: bool, minutes: Option<i64>, bare: bool, part: Option<Part>, after: Option<i64> }

/// A part of the day: when it is, if no time is said, and from which hour on a time up to 12 already is meant as it is.
#[derive(Clone, Copy)]
struct Part { usual: i64, from: i64 }
fn part(text: &str) -> Option<(Part, bool)> {
    let text = text.strip_prefix("in the ").or_else(|| text.strip_prefix("nanti ")).unwrap_or(text);
    let (text, today) = text.strip_prefix("this ").map_or((text, false), |t| (t, true));
    let of = |usual: i64, from| Some((Part { usual: usual * 60, from }, today || text == "tonight"));
    match text { "morning" | "pagi" => of(9, 0), "siang" => of(13, 10), "afternoon" => of(15, 12), "sore" => of(16, 12), "evening" | "malam" => of(19, 12), "tonight" => of(20, 12), _ => None }
}

/// Every word of it belongs to a moment: "every monday", "at 9", "tomorrow morning".
fn moment(words: &[&str], today: Day) -> Option<Said> {
    let mut said = Said::default();
    let mut i = 0;
    while i < words.len() {
        let n = (1..=4.min(words.len() - i)).rev().find(|n| one(&words[i..i + n].join(" "), today, &mut said))?;
        i += n;
    }
    (i > 0).then_some(said)
}
fn one(text: &str, today: Day, said: &mut Said) -> bool {
    let text = text.trim_end_matches(',');
    let weekday = |t: &str| { let t = t.strip_prefix("hari ").unwrap_or(t); let t = if t == "minggu" { "sunday" } else { t }; if t.contains(' ') || t.starts_with(|c: char| c.is_ascii_digit()) { None } else { day(t, today).filter(|d| (1..=7).contains(&(d.0 - today.0)) && !matches!(t, "tomorrow" | "besok" | "lusa" | "christmas" | "natal" | "xmas")) } };
    if said.every.is_none() {
        let every = match text {
            "every day" | "everyday" | "daily" | "each day" | "setiap hari" | "tiap hari" => "daily",
            "every weekday" | "on weekdays" | "weekdays" | "setiap hari kerja" | "tiap hari kerja" => "weekdays",
            "every week" | "weekly" | "setiap minggu" | "tiap minggu" => "weekly",
            "every month" | "monthly" | "setiap bulan" | "tiap bulan" => "monthly",
            _ => "",
        };
        if !every.is_empty() { said.every = Some(every); return true }
        for front in ["every ", "each ", "setiap ", "tiap "] {
            let Some(rest) = text.strip_prefix(front) else { continue };
            if let Some(d) = weekday(rest).filter(|_| said.day.is_none()) { said.every = Some("weekly"); said.day = Some(d); said.named = true; return true }
        }
    }
    if said.day.is_none() && said.after.is_none() {
        let bare = text.strip_prefix("on ").or_else(|| text.strip_prefix("pada ")).unwrap_or(text);
        let bare = bare.strip_prefix("the ").filter(|t| !t.starts_with("day ")).unwrap_or(bare);
        if let Some(d) = weekday(bare).or_else(|| (!matches!(bare, "now" | "sekarang")).then(|| day(bare.strip_prefix("tanggal ").unwrap_or(bare), today)).flatten()) { said.day = Some(d); return true }
        if let Some(far) = text.strip_prefix("in ").or_else(|| text.strip_suffix(" lagi")) {
            if let Some((days, 0)) = span(far) { said.day = Some(Day(today.0 + days)); return true }
            if said.minutes.is_none() { if let Some(s) = timer(&format!("timer {}", far.replace("an hour", "1 hour").replace("a minute", "1 minute"))) { said.after = Some(s); return true } }
        }
    }
    if said.minutes.is_none() && said.after.is_none() {
        let (rest, asked) = ["at ", "jam ", "pukul ", "@"].iter().find_map(|f| text.strip_prefix(f)).map_or((text, false), |t| (t, true));
        let sure = rest.contains([':', '.']) || rest.ends_with("am") || rest.ends_with("pm") || matches!(rest, "noon" | "midnight");
        if asked || sure { if let Some(m) = of_day(rest) { said.minutes = Some(m); said.bare = !sure; return true } }
    }
    if said.part.is_none() { if let Some((p, now)) = part(text) { if now && said.day.is_none() { said.day = Some(today) } said.part = Some(p); return true } }
    false
}

/// What is said once at the front and once at the end belongs together: "tomorrow to water the plants at 5pm".
fn both(a: Said, b: Said) -> Option<Said> {
    let twice = a.every.is_some() && b.every.is_some() || a.day.is_some() && b.day.is_some() || a.minutes.is_some() && b.minutes.is_some() || a.part.is_some() && b.part.is_some() || a.after.is_some() || b.after.is_some();
    (!twice).then(|| Said { every: a.every.or(b.every), day: a.day.or(b.day), named: a.named || b.named, minutes: a.minutes.or(b.minutes), bare: a.bare || b.bare, part: a.part.or(b.part), after: None })
}

pub fn remind(text: &str, now: i64) -> Option<Remind> {
    // ASCII only: then a place in `low` is the same place in what was typed.
    let text = text.trim();
    let low = text.to_ascii_lowercase();
    let cut = ["remind me ", "reminder ", "ingatkan saya ", "ingatkan aku ", "ingatkan "].iter().find_map(|f| low.starts_with(f).then_some(f.len()))?;
    let (words, kept): (Vec<&str>, Vec<&str>) = (low[cut..].split_whitespace().collect(), text[cut..].split_whitespace().collect());
    let here = there(None, now);
    let joins = |w: &&str| matches!(*w, "to" | "that" | "about" | "of" | "for" | "untuk" | "buat" | "tentang");
    let front = (1..=words.len().min(12)).rev().find_map(|n| Some((n, moment(&words[..n], here.day)?)));
    let mut from = front.as_ref().map_or(0, |f| f.0);
    if words.get(from).is_some_and(joins) { from += 1 }
    let back = (from + 1..words.len()).filter(|i| words.len() - i <= 12).find_map(|i| { let s = moment(&words[i..], here.day)?; Some((i, match &front { Some((_, a)) => both(*a, s)?, None => s })) });
    let (to, said) = match (back, front) { (Some(b), _) => b, (None, Some((_, s))) => (words.len(), s), _ => return None };
    let what = kept[from..to].join(" ");
    let what = what.trim_start_matches(['-', ' ']).trim(); // a program would read a dash as an option
    if what.is_empty() { return None }
    let (day, minutes) = when(said, here.day, here.minutes, now)?;
    let (y, m, d) = day.parts();
    let first = match day.0 - here.day.0 { 0 => "today".into(), 1 => "tomorrow".into(), _ => day.long() };
    let every = said.every.unwrap_or("none");
    let note = match every { "daily" => format!("Every day at {}, from {first}", clock(minutes)), "weekdays" => format!("Every weekday at {}, from {first}", clock(minutes)), "weekly" => format!("Every {} at {}, from {first}", day.name(), clock(minutes)), "monthly" => format!("Every month on day {d} at {}, from {first}", clock(minutes)), _ => format!("{}{} at {}", first[..1].to_uppercase(), &first[1..], clock(minutes)) };
    Some(Remind { at: format!("{y:04}-{m:02}-{d:02}T{}", clock(minutes)), every, what: what.into(), note })
}

fn when(said: Said, today: Day, passed: i64, now: i64) -> Option<(Day, i64)> {
    if let Some(s) = said.after { let c = there(None, now + s + 59); return Some((c.day, c.minutes)) }
    let work = |d: Day| said.every != Some("weekdays") || (d.0 + 3).rem_euclid(7) < 5; // 0: Monday
    // The times of a day that may be meant, the likelier one first.
    let hours: Vec<i64> = match (said.minutes, said.part) {
        (None, p) => vec![p.map_or(DAWN, |p| p.usual)],
        (Some(m), Some(p)) => vec![if m < 720 && m / 60 < p.from { m + 720 } else { m }],
        (Some(m), None) if said.bare && m < 720 && m >= 60 => if m / 60 < SOON { vec![m + 720] } else if said.day.is_none() || said.day == Some(today) { vec![m, m + 720] } else { vec![m] },
        (Some(m), None) => vec![m],
    };
    if said.every.is_some() && said.minutes.is_some() && !said.named && said.day.is_none() {
        // What comes again keeps its likelier time, also when that is over for today.
        return (0..8).map(|i| Day(today.0 + i)).find(|d| work(*d) && (d.0 > today.0 || hours[0] > passed)).map(|d| (d, hours[0]));
    }
    if let Some(d) = said.day {
        if said.named && d.0 == today.0 + 7 && hours[0] > passed { return Some((today, hours[0])) } // "every friday", on a Friday
        let h = hours.iter().copied().find(|h| d.0 > today.0 || d == today && *h > passed)?;
        return Some((d, h));
    }
    if let Some(h) = hours.iter().copied().find(|h| *h > passed && work(today)) { return Some((today, h)) }
    (1..8).map(|i| Day(today.0 + i)).find(|d| work(*d)).map(|d| (d, hours[0]))
}

#[cfg(test)]
mod tests {
    use super::*;
    const NOW: i64 = 1798794000; // Friday, 1 January 2027, 09:00 UTC
    // The clock of the computer the test runs on: its own day and time, so that the test holds in every zone.
    fn now() -> i64 { NOW - there(None, NOW).behind }
    fn r(text: &str) -> (String, &'static str, String) { let r = remind(text, now()).unwrap_or_else(|| panic!("{text}")); (r.at, r.every, r.what) }
    fn is(text: &str, at: &str, every: &str, what: &str) { assert_eq!(r(text), (at.to_string(), match every { "" => "none", "daily" => "daily", "weekdays" => "weekdays", "weekly" => "weekly", _ => "monthly" }, what.to_string()), "{text}") }

    #[test]
    fn once() {
        is("remind me tomorrow at 9 to water the plants", "2027-01-02T09:00", "", "water the plants");
        is("Remind me to call Mum tomorrow at 5pm", "2027-01-02T17:00", "", "call Mum");
        is("remind me tomorrow to call Mum at 5", "2027-01-02T17:00", "", "call Mum");
        is("remind me at 15:30 to leave", "2027-01-01T15:30", "", "leave");
        is("remind me at 8:30 to leave", "2027-01-02T08:30", "", "leave");
        is("remind me at 8 to leave", "2027-01-01T20:00", "", "leave"); // 8 in the morning is over
        is("remind me on monday to pay the rent", "2027-01-04T09:00", "", "pay the rent");
        is("remind me on 12 may at 7.15 am to fly", "2027-05-12T07:15", "", "fly");
        is("remind me may 12 to fly", "2027-05-12T09:00", "", "fly");
        is("remind me tonight to read page 12", "2027-01-01T20:00", "", "read page 12");
        is("remind me this evening at 8 to read", "2027-01-01T20:00", "", "read");
        is("remind me tomorrow morning about the exam", "2027-01-02T09:00", "", "the exam");
        is("remind me in 20 minutes to take the bread out", "2027-01-01T09:20", "", "take the bread out");
        is("remind me to stretch in an hour", "2027-01-01T10:00", "", "stretch");
        is("remind me in 3 days to send it", "2027-01-04T09:00", "", "send it");
        is("remind me the day after tomorrow at noon to eat", "2027-01-03T12:00", "", "eat");
        is("remind me to -v tomorrow", "2027-01-02T09:00", "", "v");
    }
    #[test]
    fn indonesian() {
        is("ingatkan saya besok jam 9 untuk menyiram tanaman", "2027-01-02T09:00", "", "menyiram tanaman");
        is("ingatkan besok jam 7 malam rapat", "2027-01-02T19:00", "", "rapat");
        is("ingatkan aku beli susu lusa jam 15.30", "2027-01-03T15:30", "", "beli susu");
        is("ingatkan saya setiap hari jam 6 pagi untuk olahraga", "2027-01-02T06:00", "daily", "olahraga");
        is("ingatkan saya setiap senin jam 8 untuk rapat", "2027-01-04T08:00", "weekly", "rapat");
        is("ingatkan saya setiap hari minggu untuk telepon ibu", "2027-01-03T09:00", "weekly", "telepon ibu");
        is("ingatkan 20 menit lagi angkat jemuran", "2027-01-01T09:20", "", "angkat jemuran");
        is("ingatkan jam 1 siang makan", "2027-01-01T13:00", "", "makan"); is("ingatkan jam 11 siang makan", "2027-01-01T11:00", "", "makan");
    }
    #[test]
    fn again() {
        is("remind me every day at 10 to drink water", "2027-01-01T10:00", "daily", "drink water");
        is("remind me every day at 8 to drink water", "2027-01-02T08:00", "daily", "drink water");
        is("remind me every weekday at 8 to leave", "2027-01-04T08:00", "weekdays", "leave");
        is("remind me every friday at 10 to clean", "2027-01-01T10:00", "weekly", "clean");
        is("remind me every friday at 8 to clean", "2027-01-08T08:00", "weekly", "clean");
        is("remind me to pay the rent every month on 5 january", "2027-01-05T09:00", "monthly", "pay the rent");
        assert_eq!(remind("remind me every friday at 10 to clean", now()).unwrap().note, "Every Friday at 10:00, from today");
        assert_eq!(remind("remind me tomorrow at 9 to go", now()).unwrap().note, "Tomorrow at 09:00");
    }
    #[test]
    fn nothing() {
        for text in ["", "remind", "remind me", "remind me to", "remind me to call", "remind me tomorrow at 9", "remind me tomorrow at 9 to ", "remind me today at 08:00 to go", "remind me at 25:00 to go", "ingatkan 10 menit", "remind me 😀", "tomorrow at 9", "remind me 31 feb to go", "remind me İ at"] { assert_eq!(remind(text, now()), None, "{text}") }
        is("remind me tomorrow to greet İpek 😀", "2027-01-02T09:00", "", "greet İpek 😀");
    }
}
