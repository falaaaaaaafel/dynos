//! What is chosen here, for which words and at what time of the day. It is kept in one small file that only its owner can read, and never leaves the computer.

use serde_json::{Value, json};
use std::{collections::HashMap, fs, io::Write, os::unix::fs::OpenOptionsExt, path::PathBuf};

const HALF: f64 = 14.0 * 86400.0; // after two weeks it counts half
const MOST: usize = 600;

#[derive(Default)]
struct One { weight: f64, last: i64, hours: [f32; 8] }

#[derive(Default)]
pub struct Habits { file: PathBuf, all: HashMap<String, One>, words: HashMap<String, Vec<(String, f64)>>, pub commands: Vec<String> }

impl Habits {
    pub fn read(file: PathBuf) -> Habits {
        let mut h = Habits { file, ..Default::default() };
        let Some(v) = fs::read(&h.file).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()) else { return h };
        for (id, o) in v["used"].as_object().into_iter().flatten() {
            let mut hours = [0.0; 8];
            for (i, x) in o[2].as_array().into_iter().flatten().take(8).enumerate() { hours[i] = x.as_f64().unwrap_or(0.0) as f32 }
            h.all.insert(id.clone(), One { weight: o[0].as_f64().unwrap_or(0.0), last: o[1].as_i64().unwrap_or(0), hours });
        }
        for (w, ids) in v["words"].as_object().into_iter().flatten() {
            h.words.insert(w.clone(), ids.as_array().into_iter().flatten().filter_map(|p| Some((p[0].as_str()?.to_string(), p[1].as_f64()?))).collect());
        }
        h.commands = v["commands"].as_array().into_iter().flatten().filter_map(|c| c.as_str().map(str::to_string)).collect();
        h
    }
    fn write(&mut self) {
        if self.all.len() > MOST { // what was not used for the longest time goes
            let mut times: Vec<i64> = self.all.values().map(|o| o.last).collect();
            times.sort_unstable();
            let old = times[times.len() - MOST];
            self.all.retain(|_, o| o.last >= old);
        }
        if self.words.len() > MOST { let all = &self.all; self.words.retain(|_, ids| ids.iter().any(|(id, n)| *n >= 2.0 && all.contains_key(id))) }
        let used: serde_json::Map<String, Value> = self.all.iter().map(|(id, o)| (id.clone(), json!([(o.weight * 1000.0).round() / 1000.0, o.last, o.hours]))).collect();
        let words: serde_json::Map<String, Value> = self.words.iter().map(|(w, ids)| (w.clone(), json!(ids))).collect();
        let text = json!({ "used": used, "words": words, "commands": self.commands }).to_string();
        let Some(dir) = self.file.parent() else { return };
        let _ = fs::create_dir_all(dir);
        let new = self.file.with_extension("new");
        let done = fs::OpenOptions::new().write(true).create(true).truncate(true).mode(0o600).open(&new).and_then(|mut f| f.write_all(text.as_bytes()));
        if done.is_ok() { let _ = fs::rename(&new, &self.file); }
    }
    fn now_worth(o: &One, now: i64) -> f64 { o.weight * 0.5f64.powf((now - o.last).max(0) as f64 / HALF) }

    pub fn used(&mut self, id: &str, asked: &str, now: i64, hour: i64) {
        let o = self.all.entry(id.to_string()).or_default();
        o.weight = Self::now_worth(o, now) + 1.0;
        o.last = now;
        for h in &mut o.hours { *h *= 0.97 }
        o.hours[(hour / 3).clamp(0, 7) as usize] += 1.0;
        if !asked.is_empty() && asked.len() <= 40 {
            let ids = self.words.entry(asked.to_string()).or_default();
            for (_, n) in ids.iter_mut() { *n *= 0.7 } // what one means now counts more than what one meant once
            match ids.iter_mut().find(|(i, _)| i == id) { Some((_, n)) => *n += 1.0, None => ids.push((id.to_string(), 1.0)) }
            ids.sort_by(|a, b| b.1.total_cmp(&a.1));
            ids.truncate(4);
        }
        self.write();
    }
    pub fn ran(&mut self, command: &str) {
        self.commands.retain(|c| c != command);
        self.commands.insert(0, command.to_string());
        self.commands.truncate(60);
        self.write();
    }
    /// It was chosen for just these letters before.
    pub fn means(&self, asked: &str, id: &str) -> bool { self.words.get(asked).is_some_and(|ids| ids.iter().any(|(i, n)| i == id && *n >= 1.0)) }
    /// How much earlier it comes because of it.
    pub fn bonus(&self, id: &str, asked: &str, now: i64) -> i32 {
        let often = self.all.get(id).map_or(0.0, |o| 45.0 * (1.0 + Self::now_worth(o, now)).ln()).min(160.0);
        // Also for what is still being typed: "fi" on the way to "fire".
        let meant = self.words.get(asked).and_then(|ids| ids.iter().find(|(i, _)| i == id)).map_or(0.0, |(_, n)| 430.0 * (1.0 - 0.5f64.powf(*n)) + 60.0);
        (often + meant) as i32
    }
    /// What comes to hand at this time of the day, the best first.
    pub fn usual(&self, now: i64, hour: i64, keep: impl Fn(&str) -> bool) -> Vec<String> {
        let at = (hour / 3).clamp(0, 7) as usize;
        let mut all: Vec<(f64, &String)> = self.all.iter().filter(|(id, _)| keep(id)).map(|(id, o)| {
            let sum: f32 = o.hours.iter().sum();
            let near = (o.hours[at] + 0.5 * (o.hours[(at + 1) % 8] + o.hours[(at + 7) % 8])) / sum.max(1.0);
            (Self::now_worth(o, now) * (0.4 + f64::from(near)), id)
        }).filter(|(w, _)| *w > 0.05).collect();
        all.sort_by(|a, b| b.0.total_cmp(&a.0).then(a.1.cmp(b.1)));
        all.into_iter().map(|(_, id)| id.clone()).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn it_learns_and_forgets() {
        let dir = std::env::temp_dir().join(format!("horizon-habit-{}", std::process::id()));
        let file = dir.join("sub/h.json");
        let mut h = Habits::read(file.clone());
        for i in 0..5 { h.used("app:mail", "m", 1000 + i, 9) }
        h.used("app:music", "m", 2000, 21);
        assert!(h.bonus("app:mail", "m", 2000) > h.bonus("app:music", "", 2000));
        assert_eq!(h.usual(2000, 9, |_| true)[0], "app:mail");
        h.used("app:music", "m", 2001, 21); h.used("app:music", "m", 2002, 21);
        assert!(h.bonus("app:music", "m", 2002) > h.bonus("app:mail", "m", 2002) - 100);
        h.ran("ls"); h.ran("df -h"); h.ran("ls");
        let again = Habits::read(file.clone());
        assert_eq!(again.commands, ["ls", "df -h"]);
        assert_eq!(again.bonus("app:mail", "m", 2000), h.bonus("app:mail", "m", 2000));
        assert!(again.bonus("app:mail", "", 2000) > again.bonus("app:mail", "", 2000 + 90 * 86400));
        use std::os::unix::fs::PermissionsExt;
        assert_eq!(fs::metadata(&file).unwrap().permissions().mode() & 0o777, 0o600);
        fs::write(&file, b"not json").unwrap();
        assert!(Habits::read(file).commands.is_empty());
        let _ = fs::remove_dir_all(dir);
    }
}
