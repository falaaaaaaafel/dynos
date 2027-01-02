//! Times and dates: time in tokyo, 3pm london in jakarta, today + 45 days, days until 25 dec, 90 hari lagi, 17 august 1945.

use std::ffi::CString;

pub struct Said { pub title: String, pub note: String }

#[derive(Clone, Copy, PartialEq, Debug)]
pub struct Day(pub i64); // since 1 January 1970

impl Day {
    /// (Howard Hinnant, days_from_civil)
    pub fn of(y: i64, m: i64, d: i64) -> Option<Day> {
        if !(1..=12).contains(&m) || d < 1 || d > length(y, m) || !(1..=9999).contains(&y) { return None }
        let y = if m <= 2 { y - 1 } else { y };
        let era = y.div_euclid(400);
        let yoe = y - era * 400;
        let doy = (153 * (if m > 2 { m - 3 } else { m + 9 }) + 2) / 5 + d - 1;
        Some(Day(era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468))
    }
    pub fn parts(self) -> (i64, i64, i64) {
        let z = self.0 + 719468;
        let era = z.div_euclid(146097);
        let doe = z - era * 146097;
        let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        let mp = (5 * doy + 2) / 153;
        let m = if mp < 10 { mp + 3 } else { mp - 9 };
        (yoe + era * 400 + i64::from(m <= 2), m, doy - (153 * mp + 2) / 5 + 1)
    }
    pub fn name(self) -> &'static str { ["Thursday", "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday"][self.0.rem_euclid(7) as usize] }
    pub fn long(self) -> String { let (y, m, d) = self.parts(); format!("{}, {d} {} {y}", self.name(), MONTHS[m as usize - 1].0) }
    fn months(self, by: i64) -> Option<Day> { let (y, m, d) = self.parts(); let all = y * 12 + m - 1 + by; let (y, m) = (all.div_euclid(12), all.rem_euclid(12) + 1); Day::of(y, m, d.min(length(y, m))) }
    /// 1 to 53, as in ISO 8601.
    fn week(self) -> i64 { let thursday = Day(self.0 - (self.0 + 3).rem_euclid(7) + 3); let (y, ..) = thursday.parts(); (thursday.0 - Day::of(y, 1, 1).map_or(0, |d| d.0)) / 7 + 1 }
}
fn length(y: i64, m: i64) -> i64 { match m { 2 => if y % 4 == 0 && (y % 100 != 0 || y % 400 == 0) { 29 } else { 28 }, 4 | 6 | 9 | 11 => 30, _ => 31 } }

const MONTHS: [(&str, &[&str]); 12] = [("January", &["jan", "januari"]), ("February", &["feb", "februari"]), ("March", &["mar", "maret"]), ("April", &["apr"]), ("May", &["mei"]), ("June", &["jun", "juni"]), ("July", &["jul", "juli"]), ("August", &["aug", "agustus", "agu"]), ("September", &["sep", "sept"]), ("October", &["oct", "oktober", "okt"]), ("November", &["nov", "nopember"]), ("December", &["dec", "desember", "des"])];
fn month(word: &str) -> Option<i64> { MONTHS.iter().position(|(n, o)| n.eq_ignore_ascii_case(word) || o.contains(&word)).map(|i| i as i64 + 1) }

/// A date as people write it. Without a year it is the next one.
pub fn day(text: &str, today: Day) -> Option<Day> {
    let text = text.trim().trim_end_matches('?').trim();
    let (year, ..) = today.parts();
    match text {
        "today" | "now" | "hari ini" | "sekarang" => return Some(today),
        "tomorrow" | "besok" => return Some(Day(today.0 + 1)),
        "yesterday" | "kemarin" => return Some(Day(today.0 - 1)),
        "the day after tomorrow" | "lusa" => return Some(Day(today.0 + 2)),
        "christmas" | "natal" | "xmas" => return ahead(year, 12, 25, today),
        "new year" | "tahun baru" => return ahead(year, 1, 1, today),
        "new years eve" | "new year's eve" | "malam tahun baru" => return ahead(year, 12, 31, today),
        _ => {}
    }
    let next = text.strip_prefix("next ").or_else(|| text.strip_suffix(" depan")).unwrap_or(text);
    if let Some(i) = [["monday", "senin", "mon"], ["tuesday", "selasa", "tue"], ["wednesday", "rabu", "wed"], ["thursday", "kamis", "thu"], ["friday", "jumat", "fri"], ["saturday", "sabtu", "sat"], ["sunday", "ahad", "sun"]].iter().position(|n| n.contains(&next)) {
        let now = (today.0 + 3).rem_euclid(7); // 0: Monday
        return Some(Day(today.0 + (i as i64 - now - 1).rem_euclid(7) + 1));
    }
    let parts: Vec<&str> = text.split(|c: char| matches!(c, ' ' | '-' | '/' | '.' | ',')).filter(|p| !p.is_empty() && *p != "of").collect();
    let number = |p: &str| p.trim_end_matches("st").trim_end_matches("nd").trim_end_matches("rd").trim_end_matches("th").parse::<i64>().ok();
    let full = |y: i64, p: &str| if p.len() <= 2 { if y < 70 { 2000 + y } else { 1900 + y } } else { y };
    match parts[..] {
        [a, b, c] => {
            if let (Some(y), 4) = (number(a), a.len()) { return Day::of(y, number(b).or_else(|| month(b))?, number(c)?) }
            let y = full(number(c)?, c);
            if let Some(m) = month(b) { return Day::of(y, m, number(a)?) }
            if let Some(m) = month(a) { return Day::of(y, m, number(b)?) }
            Day::of(y, number(b)?, number(a)?) // 25/12/2026, as it is written in most of the world
        }
        [a, b] => match (month(a), month(b)) { (Some(m), None) => ahead(year, m, number(b)?, today), (None, Some(m)) => ahead(year, m, number(a)?, today), _ => None },
        _ => None,
    }
}
fn ahead(y: i64, m: i64, d: i64, today: Day) -> Option<Day> { (0..9).filter_map(|i| Day::of(y + i, m, d)).find(|t| t.0 >= today.0) }

fn far(days: i64) -> String {
    match days { 0 => "today".into(), 1 => "tomorrow".into(), -1 => "yesterday".into(), _ => {
        let n = days.abs();
        let more = if n >= 14 { format!(", {} {}", if n % 7 == 0 { (n / 7).to_string() } else { format!("about {}", (n + 3) / 7) }, "weeks") } else { String::new() };
        if days > 0 { format!("in {n} days{more}") } else { format!("{n} days ago{more}") }
    } }
}

/// "3 weeks", "45 hari": how far, or in months.
pub fn span(text: &str) -> Option<(i64, i64)> {
    let (mut days, mut months, mut any) = (0i64, 0i64, false);
    let mut words = text.split_whitespace().filter(|w| !matches!(*w, "and" | "dan"));
    while let Some(w) = words.next() {
        let cut = w.find(|c: char| !c.is_ascii_digit()).unwrap_or(w.len());
        let n: i64 = if w == "a" || w == "an" || w == "satu" { 1 } else { w[..cut].parse().ok().filter(|n| *n < 1_000_000)? };
        let name = if cut < w.len() && w != "a" && w != "an" && w != "satu" { &w[cut..] } else { words.next()? };
        match name { "day" | "days" | "d" | "hari" => days += n, "week" | "weeks" | "w" | "minggu" | "pekan" => days += n * 7, "month" | "months" | "bulan" => months += n, "year" | "years" | "y" | "tahun" => months += n * 12, _ => return None }
        any = true;
    }
    any.then_some((days, months))
}
fn moved(from: Day, (days, months): (i64, i64), way: i64) -> Option<Day> { from.months(months * way).map(|d| Day(d.0 + days * way)) }

pub fn date(text: &str, today: Day) -> Option<Said> {
    let text = text.trim();
    let tell = |d: Day| Some(Said { title: d.long(), note: format!("{}, week {}", far(d.0 - today.0), d.week()) });
    for front in ["days until ", "days till ", "days to ", "how long until ", "how many days until ", "time until ", "berapa hari lagi ", "berapa hari sampai ", "hari sampai ", "hari menuju "] {
        if let Some(rest) = text.strip_prefix(front) {
            let d = day(rest, today)?;
            let n = d.0 - today.0;
            return Some(Said { title: match n { 1 => "1 day".into(), _ => format!("{} days", crate::sums::say(n as f64, true)) }, note: format!("until {}", d.long()) });
        }
    }
    for front in ["days since ", "how long since ", "how many days since ", "berapa hari sejak ", "hari sejak "] {
        if let Some(rest) = text.strip_prefix(front) {
            let mut d = day(rest, today)?;
            while d.0 > today.0 { d = d.months(-12)? }
            return Some(Said { title: format!("{} days", crate::sums::say((today.0 - d.0) as f64, true)), note: format!("since {}", d.long()) });
        }
    }
    for back in [" from now", " from today", " lagi", " dari sekarang", " ahead"] { if let Some(s) = text.strip_suffix(back).and_then(span) { return tell(moved(today, s, 1)?) } }
    if let Some(s) = text.strip_prefix("in ").and_then(span) { return tell(moved(today, s, 1)?) }
    for back in [" ago", " yang lalu", " lalu"] { if let Some(s) = text.strip_suffix(back).and_then(span) { return tell(moved(today, s, -1)?) } }
    for (sign, way) in [(" + ", 1), (" plus ", 1), (" tambah ", 1), (" - ", -1), (" minus ", -1), (" kurang ", -1), ("+", 1)] {
        if let Some((a, b)) = text.split_once(sign) {
            if let (Some(a), Some(s)) = (day(a, today), span(b)) { return tell(moved(a, s, way)?) }
            if let (-1, Some(a), Some(b)) = (way, day(a, today), day(b, today)) { return Some(Said { title: format!("{} days", a.0 - b.0), note: format!("from {} to {}", b.long(), a.long()) }) }
        }
    }
    if matches!(text, "week number" | "what week is it" | "minggu ke berapa") { return Some(Said { title: format!("Week {}", today.week()), note: today.long() }) }
    if text == "now" || text == "sekarang" { return None }
    tell(day(text, today)?)
}

// ---- zones -----------------------------------------------------------------------------
#[rustfmt::skip]
const PLACES: &[(&str, &str)] = &[("wib", "Asia/Jakarta"), ("wita", "Asia/Makassar"), ("wit", "Asia/Jayapura"), ("indonesia", "Asia/Jakarta"), ("bandung", "Asia/Jakarta"), ("surabaya", "Asia/Jakarta"), ("yogyakarta", "Asia/Jakarta"), ("medan", "Asia/Jakarta"), ("bali", "Asia/Makassar"), ("denpasar", "Asia/Makassar"), ("papua", "Asia/Jayapura"),
    ("utc", "UTC"), ("gmt", "UTC"), ("est", "America/New_York"), ("edt", "America/New_York"), ("cst", "America/Chicago"), ("mst", "America/Denver"), ("pst", "America/Los_Angeles"), ("pdt", "America/Los_Angeles"), ("cet", "Europe/Paris"), ("cest", "Europe/Paris"), ("bst", "Europe/London"), ("jst", "Asia/Tokyo"), ("kst", "Asia/Seoul"), ("ist", "Asia/Kolkata"), ("aest", "Australia/Sydney"),
    ("san francisco", "America/Los_Angeles"), ("sf", "America/Los_Angeles"), ("california", "America/Los_Angeles"), ("la", "America/Los_Angeles"), ("seattle", "America/Los_Angeles"), ("cupertino", "America/Los_Angeles"), ("las vegas", "America/Los_Angeles"), ("nyc", "America/New_York"), ("boston", "America/New_York"), ("washington", "America/New_York"), ("miami", "America/New_York"), ("texas", "America/Chicago"), ("houston", "America/Chicago"), ("hawaii", "Pacific/Honolulu"),
    ("uk", "Europe/London"), ("england", "Europe/London"), ("inggris", "Europe/London"), ("germany", "Europe/Berlin"), ("jerman", "Europe/Berlin"), ("munich", "Europe/Berlin"), ("frankfurt", "Europe/Berlin"), ("france", "Europe/Paris"), ("prancis", "Europe/Paris"), ("spain", "Europe/Madrid"), ("spanyol", "Europe/Madrid"), ("barcelona", "Europe/Madrid"), ("italy", "Europe/Rome"), ("italia", "Europe/Rome"), ("milan", "Europe/Rome"), ("netherlands", "Europe/Amsterdam"), ("belanda", "Europe/Amsterdam"), ("turkey", "Europe/Istanbul"), ("turki", "Europe/Istanbul"), ("switzerland", "Europe/Zurich"), ("swiss", "Europe/Zurich"), ("geneva", "Europe/Zurich"), ("russia", "Europe/Moscow"),
    ("japan", "Asia/Tokyo"), ("jepang", "Asia/Tokyo"), ("osaka", "Asia/Tokyo"), ("kyoto", "Asia/Tokyo"), ("korea", "Asia/Seoul"), ("china", "Asia/Shanghai"), ("cina", "Asia/Shanghai"), ("beijing", "Asia/Shanghai"), ("shenzhen", "Asia/Shanghai"), ("india", "Asia/Kolkata"), ("mumbai", "Asia/Kolkata"), ("delhi", "Asia/Kolkata"), ("bangalore", "Asia/Kolkata"), ("mecca", "Asia/Riyadh"), ("mekkah", "Asia/Riyadh"), ("makkah", "Asia/Riyadh"), ("medina", "Asia/Riyadh"), ("madinah", "Asia/Riyadh"), ("saudi arabia", "Asia/Riyadh"), ("arab saudi", "Asia/Riyadh"), ("abu dhabi", "Asia/Dubai"), ("malaysia", "Asia/Kuala_Lumpur"), ("thailand", "Asia/Bangkok"), ("vietnam", "Asia/Ho_Chi_Minh"), ("philippines", "Asia/Manila"), ("egypt", "Africa/Cairo"), ("mesir", "Africa/Cairo"),
    ("australia", "Australia/Sydney"), ("canberra", "Australia/Sydney"), ("new zealand", "Pacific/Auckland"), ("brazil", "America/Sao_Paulo"), ("rio de janeiro", "America/Sao_Paulo"), ("rio", "America/Sao_Paulo")];

pub struct Zones { all: Vec<String> }

impl Zones {
    pub fn read() -> Zones {
        let text = std::fs::read_to_string("/usr/share/zoneinfo/zone.tab").unwrap_or_default();
        Zones { all: text.lines().filter(|l| !l.starts_with('#')).filter_map(|l| l.split('\t').nth(2)).map(str::to_string).collect() }
    }
    /// The name of the zone, and that of the place as it is written.
    fn of(&self, place: &str) -> Option<(String, String)> {
        let place = place.trim().trim_end_matches('?').trim();
        let nice = |p: &str| if p.len() <= 4 && PLACES.iter().take(26).any(|(n, _)| *n == p) || matches!(p, "uk" | "nyc" | "la" | "sf") { p.to_uppercase() } else { p.split(' ').map(|w| { let mut c = w.chars(); c.next().map_or(String::new(), |f| f.to_uppercase().collect::<String>() + c.as_str()) }).collect::<Vec<_>>().join(" ") };
        if let Some((_, z)) = PLACES.iter().find(|(n, _)| *n == place) { return Some((z.to_string(), nice(place))) }
        let wanted = place.replace(' ', "_");
        self.all.iter().find(|z| z.rsplit('/').next().is_some_and(|c| c.eq_ignore_ascii_case(&wanted))).map(|z| (z.clone(), nice(place)))
    }
}

pub struct Clock { pub day: Day, pub minutes: i64, pub behind: i64 }

/// What a clock there shows. Only one thread asks, and nothing else here reads the zone while it is another one.
pub fn there(zone: Option<&str>, at: i64) -> Clock {
    let mut tm: libc::tm = unsafe { std::mem::zeroed() };
    let t = at as libc::time_t;
    unsafe {
        let before = std::env::var("TZ").ok();
        if let Some(z) = zone { let z = CString::new(format!(":{z}")).unwrap_or_default(); libc::setenv(c"TZ".as_ptr(), z.as_ptr(), 1); tzset() }
        libc::localtime_r(&t, &mut tm);
        if zone.is_some() {
            match before.and_then(|b| CString::new(b).ok()) { Some(b) => { libc::setenv(c"TZ".as_ptr(), b.as_ptr(), 1); } None => { libc::unsetenv(c"TZ".as_ptr()); } }
            tzset();
        }
    }
    Clock { day: Day::of(i64::from(tm.tm_year) + 1900, i64::from(tm.tm_mon) + 1, i64::from(tm.tm_mday)).unwrap_or(Day(0)), minutes: i64::from(tm.tm_hour) * 60 + i64::from(tm.tm_min), behind: tm.tm_gmtoff as i64 }
}
unsafe extern "C" { fn tzset(); }

pub fn today(now: i64) -> Day { there(None, now).day }
pub fn hour(now: i64) -> i64 { there(None, now).minutes / 60 }

pub fn clock(minutes: i64) -> String { format!("{:02}:{:02}", minutes / 60, minutes % 60) }

/// 3pm, 15:30, 7.15 am, noon, jam 9
pub fn of_day(text: &str) -> Option<i64> {
    let text = text.trim();
    let text = text.strip_prefix("jam ").or_else(|| text.strip_prefix("pukul ")).unwrap_or(text);
    match text { "noon" => return Some(720), "midnight" => return Some(0), _ => {} }
    let low = text.replace(' ', "");
    let (body, half) = if let Some(b) = low.strip_suffix("pm") { (b, Some(12)) } else if let Some(b) = low.strip_suffix("am") { (b, Some(0)) } else { (low.as_str(), None) };
    let (h, m) = body.split_once([':', '.']).map_or((body, None), |(h, m)| (h, Some(m)));
    if half.is_none() && m.is_none() && !text.starts_with(|c: char| c.is_ascii_digit()) { return None }
    let (h, m): (i64, i64) = (h.parse().ok()?, m.map_or(Some(0), |m| (m.len() == 2).then(|| m.parse().ok()).flatten())?);
    let h = match half { Some(add) if (1..=12).contains(&h) => h % 12 + add, Some(_) => return None, None => h };
    ((0..24).contains(&h) && (0..60).contains(&m)).then_some(h * 60 + m)
}

fn apart(minutes: i64) -> String { let (a, s) = (minutes.abs(), if minutes > 0 { "ahead" } else { "behind" }); if minutes == 0 { "same time as here".into() } else if a % 60 == 0 { format!("{} h {s}", a / 60) } else { format!("{} h {} min {s}", a / 60, a % 60) } }

pub fn time(text: &str, zones: &Zones, now: i64) -> Option<Said> {
    let text = text.trim().trim_end_matches('?').trim();
    for front in ["time in ", "what time is it in ", "current time in ", "jam berapa di ", "waktu di ", "jam di ", "time at "] {
        if let Some(place) = text.strip_prefix(front) { return tell_now(zones.of(place)?, now) }
    }
    for back in [" time", " time now"] { if let Some(z) = text.strip_suffix(back).and_then(|p| zones.of(p)) { return tell_now(z, now) } }
    if matches!(text, "time" | "now" | "sekarang" | "jam berapa" | "what time is it") { let c = there(None, now); return Some(Said { title: clock(c.minutes), note: format!("{}, week {}", c.day.long(), c.day.week()) }) }
    // 3pm london in jakarta
    let (front, goal) = [" in ", " to ", " ke ", " di "].iter().filter_map(|w| text.rsplit_once(w)).find_map(|(a, b)| Some((a, zones.of(b)?))).map_or((text, None), |(a, z)| (a, Some(z)));
    let at = front.char_indices().filter(|(_, c)| *c == ' ').map(|(i, _)| i).chain([front.len()]).filter_map(|i| Some((i, of_day(&front[..i])?))).last();
    let (cut, minutes) = at?;
    let rest = front[cut..].trim();
    let from = if rest.is_empty() { None } else { Some(zones.of(rest)?) };
    if from.is_none() && goal.is_none() { return None }
    // That clock time there, today: first as if it were UTC, then with what it is behind at that moment.
    let zone = from.as_ref().map(|z| z.0.as_str());
    let local = there(zone, now).day.0 * 86400 + minutes * 60;
    let mut moment = local - there(zone, now).behind;
    moment = local - there(zone, moment).behind;
    let out = there(goal.as_ref().map(|z| z.0.as_str()), moment);
    let days = match out.day.0 * 86400 - there(zone, moment).day.0 * 86400 { 0 => "", d if d > 0 => ", the next day", _ => ", the day before" };
    let name = |z: &Option<(String, String)>| z.as_ref().map_or("here".to_string(), |z| format!("in {}", z.1));
    Some(Said { title: clock(out.minutes), note: format!("{}{days}, when it is {} {}", name(&goal), clock(minutes), name(&from)) })
}
fn tell_now((zone, name): (String, String), now: i64) -> Option<Said> {
    let (c, here) = (there(Some(&zone), now), there(None, now));
    let when = match c.day.0 - here.day.0 { 0 => "today", 1 => "tomorrow", -1 => "yesterday", _ => "" };
    Some(Said { title: clock(c.minutes), note: format!("in {name}, {when}, {}", apart((c.behind - here.behind) / 60)) })
}

/// "timer 10 min", "5 menit", "1h 30m": seconds.
pub fn timer(text: &str) -> Option<i64> {
    let rest = text.strip_prefix("timer ").or_else(|| text.strip_suffix(" timer")).or_else(|| text.strip_prefix("remind me in ")).or_else(|| text.strip_prefix("ingatkan "))?;
    let rest = rest.trim_start_matches("for ").trim_start_matches("untuk ");
    let (mut all, mut number, mut word) = (0i64, String::new(), String::new());
    let mut end = |number: &mut String, word: &mut String| -> Option<()> {
        if number.is_empty() { return if word.is_empty() { Some(()) } else { None } }
        let n: f64 = number.replace(',', ".").parse().ok()?;
        let by = match word.as_str() { "s" | "sec" | "secs" | "second" | "seconds" | "detik" => 1.0, "" | "m" | "min" | "mins" | "minute" | "minutes" | "menit" => 60.0, "h" | "hr" | "hour" | "hours" | "jam" => 3600.0, _ => return None };
        all += (n * by) as i64;
        number.clear(); word.clear();
        Some(())
    };
    for c in rest.chars() {
        if c.is_ascii_digit() || matches!(c, '.' | ',') { if !word.is_empty() { end(&mut number, &mut word)? } number.push(c) } else if c.is_alphabetic() { word.push(c) } else if c != ' ' { return None }
    }
    end(&mut number, &mut word)?;
    (1..=86400 * 7).contains(&all).then_some(all)
}

#[cfg(test)]
mod tests {
    use super::*;
    const NOW: i64 = 1798794000; // Friday, 1 January 2027, 09:00 UTC
    fn d(text: &str) -> (String, String) { let s = date(text, Day::of(2027, 1, 1).unwrap()).unwrap_or_else(|| panic!("{text}")); (s.title, s.note) }

    #[test]
    fn calendar() {
        for n in (-700000..700000).step_by(977) { let (y, m, day) = Day(n).parts(); if y >= 1 { assert_eq!(Day::of(y, m, day), Some(Day(n))) } }
        assert_eq!(Day::of(2027, 1, 1).unwrap().0, NOW / 86400); assert_eq!(Day::of(2026, 2, 29), None);
        assert_eq!(Day::of(2027, 1, 1).unwrap().week(), 53); assert_eq!(Day::of(2027, 1, 4).unwrap().week(), 1); assert_eq!(Day::of(2026, 12, 31).unwrap().week(), 53);
    }
    #[test]
    fn dates() {
        assert_eq!(d("days until 25 dec").0, "358 days"); assert_eq!(d("berapa hari lagi 17 agustus").0, "228 days"); assert_eq!(d("today + 45 days").0, "Monday, 15 February 2027"); assert_eq!(d("90 hari lagi").0, "Thursday, 1 April 2027"); assert_eq!(d("2 weeks ago").0, "Friday, 18 December 2026");
        assert_eq!(d("17 august 1945").0, "Friday, 17 August 1945"); assert_eq!(d("august 17, 1945").0, "Friday, 17 August 1945"); assert_eq!(d("2026-12-25").0, "Friday, 25 December 2026"); assert_eq!(d("25/12/2026").0, "Friday, 25 December 2026"); assert_eq!(d("next monday").0, "Monday, 4 January 2027"); assert_eq!(d("friday").0, "Friday, 8 January 2027"); assert_eq!(d("in 1 month").0, "Monday, 1 February 2027"); assert_eq!(d("tomorrow").1, "tomorrow, week 53");
        assert_eq!(d("25 dec - 1 jan").0, "358 days");
        for text in ["", "may", "3 blind mice", "12", "1/2", "99/99/2026", "hello + 3 days", "31 feb", "in 3 apples", "😀"] { assert!(date(text, Day(20000)).is_none(), "{text}") }
    }
    #[test]
    fn times() {
        let z = Zones::read();
        if z.all.is_empty() { return }
        assert_eq!(of_day("3pm"), Some(900)); assert_eq!(of_day("12 am"), Some(0)); assert_eq!(of_day("7.15 am"), Some(435)); assert_eq!(of_day("15:30"), Some(930)); assert_eq!(of_day("25:00"), None); assert_eq!(of_day("13pm"), None);
        let s = time("3pm london in jakarta", &z, NOW).unwrap(); assert_eq!(s.title, "22:00"); assert!(s.note.contains("in Jakarta"));
        assert_eq!(time("time in tokyo", &z, NOW).unwrap().title, "18:00"); assert_eq!(time("jam berapa di new york", &z, NOW).unwrap().title, "04:00"); assert_eq!(time("tokyo time", &z, NOW).unwrap().title, "18:00"); assert!(time("20:00 pst to tokyo", &z, NOW).unwrap().note.contains("next day"));
        for text in ["", "time in nowhere", "3pm", "one time", "15 in tokyo drift", "pm london"] { assert!(time(text, &z, NOW).is_none(), "{text}") }
    }
    #[test]
    fn timers() { assert_eq!(timer("timer 10 min"), Some(600)); assert_eq!(timer("timer 5"), Some(300)); assert_eq!(timer("timer 1h 30m"), Some(5400)); assert_eq!(timer("10 menit timer"), Some(600)); assert_eq!(timer("timer"), None); assert_eq!(timer("timer abc"), None); assert_eq!(timer("timer 0"), None); }
}
