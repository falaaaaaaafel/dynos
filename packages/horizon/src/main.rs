//! What Horizon thinks with (shell/panels/Horizon.qml draws it). It hears one line of JSON for each thing it is asked and answers with one, and ends
//! when nobody is there to ask. Nothing that is typed leaves the computer: a search of the web is only offered, and opened when it is chosen.
//!
//!   {"do":"know","things":[{"id","kind","title","note","words","on"}]}   apps, windows, and what the desktop can do; `on`: an app that runs
//!   {"do":"find","n":1,"q":"fire","only":""}   →  {"n":1,"q":"fire","answer":{…},"hits":[{"id","kind","title","note",…}]}
//!   {"do":"used","id":"app:firefox","q":"fire"}   {"do":"run","q":"df -h"}  →  {"run":{"q","text","done","code"}}   {"do":"stop"}   {"do":"clip","id":"12"}

mod colour; mod files; mod habit; mod lists; mod remind; mod runs; mod sums; mod text; mod units; mod when;

use serde_json::{Value, json};
use std::{collections::HashMap, io::{BufRead, Write}, path::PathBuf, sync::{Arc, Mutex, RwLock}, thread, time::{SystemTime, UNIX_EPOCH}};
use text::{fits, plain, said_otherwise};

struct Thing { id: String, kind: String, title: String, note: String, plain: String, words: String, on: bool }

/// What is read in the background while the first letters are typed.
#[derive(Default)]
struct Shelf { files: files::Files, signs: Vec<lists::Sign>, pages: Vec<lists::Page>, clips: Vec<lists::Clip>, ready: bool }

struct Mind { home: PathBuf, share: PathBuf, things: Vec<Thing>, habits: habit::Habits, shelf: Arc<RwLock<Shelf>>, zones: when::Zones, programs: Vec<String>, run: runs::Run }

struct Hit { score: i32, v: Value }

fn now() -> i64 { SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_secs() as i64) }

/// How many of a kind are shown, and how much earlier or later that kind comes.
fn rule(kind: &str) -> (usize, i32) { match kind { "app" => (6, 60), "window" => (4, 10), "do" => (5, 25), "page" => (5, -20), "file" => (8, -60), "folder" => (4, -50), "sign" => (8, -230), "clip" => (4, -260), "offer" => (3, -40), _ => (3, 0) } }

const SITES: &[(&str, &str, &str)] = &[("yt", "YouTube", "https://www.youtube.com/results?search_query="), ("youtube", "YouTube", "https://www.youtube.com/results?search_query="), ("wiki", "Wikipedia", "https://en.wikipedia.org/w/index.php?search="), ("wikipedia", "Wikipedia", "https://en.wikipedia.org/w/index.php?search="), ("gh", "GitHub", "https://github.com/search?q="), ("github", "GitHub", "https://github.com/search?q="), ("maps", "Maps", "https://www.google.com/maps/search/"), ("peta", "Maps", "https://www.google.com/maps/search/"), ("arch", "the Arch Wiki", "https://wiki.archlinux.org/index.php?search="), ("translate", "Translate", "https://translate.google.com/?op=translate&text="), ("terjemahkan", "Translate", "https://translate.google.com/?op=translate&text="), ("img", "Images", "https://www.google.com/search?tbm=isch&q="), ("g", "Google", "https://www.google.com/search?q="), ("google", "Google", "https://www.google.com/search?q=")];

/// What people call a program that has another name of its own. It counts like the name itself.
const CALLED: &[(&str, &str)] = &[("chromium", "google chrome"), ("chromium", "chrome"), ("thunderbird", "mail"), ("thunderbird", "email"), ("vault", "finder"), ("vault", "file manager"), ("quantum", "terminal"), ("constants", "settings"), ("constants", "system settings"), ("sigma", "calculator")];

fn coded(text: &str) -> String { text.bytes().map(|b| if b.is_ascii_alphanumeric() || b"-_.~".contains(&b) { (b as char).to_string() } else { format!("%{b:02X}") }).collect() }

/// An address, if it is one.
fn address(text: &str) -> Option<String> {
    if text.contains(char::is_whitespace) { return None }
    if let Some(r) = text.strip_prefix("https://").or_else(|| text.strip_prefix("http://")) { return (r.len() > 1).then(|| text.to_string()) }
    let host = text.split(['/', '?', '#']).next()?;
    let (name, port) = host.split_once(':').map_or((host, ""), |(n, p)| (n, p));
    if !port.bytes().all(|c| c.is_ascii_digit()) { return None }
    if name == "localhost" || name.split('.').count() == 4 && name.split('.').all(|p| p.parse::<u8>().is_ok()) { return Some(format!("http://{text}")) }
    let (_, last) = name.rsplit_once('.')?;
    const ENDS: &[&str] = &["com", "org", "net", "io", "dev", "app", "ai", "co", "id", "me", "tv", "gg", "xyz", "edu", "gov", "info", "uk", "de", "fr", "nl", "jp", "sg", "my", "au", "us", "eu", "ru", "in", "sh", "so", "to", "fm", "cloud", "site", "online", "store", "tech", "page", "blog", "wiki", "news"];
    (ENDS.contains(&last.to_lowercase().as_str()) && !name.starts_with('.') && !name.contains("..") && name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'.' || c == b'-')).then(|| format!("https://{text}"))
}

impl Mind {
    fn answer(&self, q: &str, now: i64) -> Option<Value> {
        let low = q.trim().to_lowercase();
        let say = |kind: &str, title: String, note: String, value: String| Some(json!({ "kind": kind, "title": title, "note": note, "value": value }));
        if let Some(c) = colour::colour(&low) { return Some(json!({ "kind": "colour", "title": c.hex, "note": format!("{}   {}", c.rgb, c.hsl), "value": c.hex, "swatch": c.hex })) }
        if let Some(s) = when::time(&low, &self.zones, now) { return say("time", s.title.clone(), s.note, s.title) }
        if let Some(s) = when::date(&low, when::today(now)) { return say("date", s.title.clone(), s.note, s.title) }
        if let Some((said, name)) = sums::based(&low) { return say("sum", said.clone(), name, said) }
        if let Some(t) = units::turned(q).or_else(|| units::turned(&low)) { return say("unit", t.said, format!("{} is", t.from), t.value) }
        if let Some(s) = sums::sum(&low) { return say("sum", sums::say(s.value, true), q.trim().trim_end_matches('=').trim().to_string(), sums::say(s.value, false)) }
        None
    }

    fn of_thing(t: &Thing) -> Value { json!({ "id": t.id, "kind": t.kind, "title": t.title, "note": t.note, "on": t.on }) }
    fn of_file(&self, f: &files::Found) -> Value {
        let dir = f.path.parent().map_or(String::new(), |p| p.strip_prefix(&self.home).map_or_else(|_| p.display().to_string(), |r| if r.as_os_str().is_empty() { "Home".into() } else { r.display().to_string() }));
        json!({ "id": format!("file:{}", f.path.display()), "kind": if f.folder { "folder" } else { "file" }, "title": f.name, "note": dir, "path": f.path.display().to_string(), "changed": f.changed, "size": f.size })
    }

    /// quit firefox, tutup firefox; volume 40, kecerahan 70; timer 10 min; yt cats
    fn orders(&self, q: &str, hits: &mut Vec<Hit>) {
        let low = q.trim().to_lowercase();
        let Some((verb, rest)) = low.split_once(' ') else { return };
        let rest = rest.trim();
        if let Some(what) = match verb { "quit" | "close" | "tutup" | "exit" => Some("quit"), "hide" | "sembunyikan" => Some("hide"), _ => None } {
            let asked = plain(rest);
            for t in self.things.iter().filter(|t| t.kind == "app" && t.on) {
                let s = fits(&t.plain, &asked, true);
                if s > 300 { hits.push(Hit { score: s + 200, v: json!({ "id": format!("{what}:{}", t.id.trim_start_matches("app:")), "kind": "do", "title": format!("{} {}", if what == "quit" { "Quit" } else { "Hide" }, t.title), "note": if what == "quit" { "Its windows may ask first" } else { "Into the Dock" }, "glyph": if what == "quit" { "x" } else { "eye-off" } }) }) }
            }
        }
        if let (Some((id, name, glyph)), Ok(n)) = (match verb { "volume" | "sound" | "suara" => Some(("volume", "Volume", "volume-2")), "brightness" | "kecerahan" => Some(("brightness", "Brightness", "sun")), _ => None }, rest.trim_end_matches('%').trim().parse::<u32>()) {
            if n <= 100 { hits.push(Hit { score: 1200, v: json!({ "id": format!("{id}:{n}"), "kind": "do", "title": format!("{name} to {n}%"), "note": "Sets it at once", "glyph": glyph }) }) }
        }
        if let Some((_, name, url)) = SITES.iter().find(|s| s.0 == verb) {
            if !rest.is_empty() { let words = &q.trim()[verb.len()..].trim(); hits.push(Hit { score: 990, v: json!({ "id": format!("web:{url}{}", coded(words)), "kind": "web", "title": format!("Search {name} for “{words}”"), "note": "", "glyph": "globe" }) }) }
        }
    }

    fn find(&mut self, q: &str, only: &str) -> Value {
        let (now, asked) = (now(), plain(q));
        let hour = when::hour(now);
        if let Some(command) = q.trim_start().strip_prefix('>') { return json!({ "answer": null, "hits": self.commands(command.trim()) }) }
        let shelf = self.shelf.read().unwrap_or_else(|e| e.into_inner());
        if asked.is_empty() && !q.trim().starts_with(['/', '~', ':']) { return json!({ "answer": null, "hits": self.before(&shelf, now, hour, only) }) }
        if let Some(all) = files::along(q.trim_start(), &self.home, 40) {
            return json!({ "answer": null, "hits": all.iter().map(|f| self.of_file(f)).collect::<Vec<_>>() });
        }
        let mut hits: Vec<Hit> = Vec::new();
        let sign_only = q.trim_start().starts_with(':') || only == "sign";
        let clip_only = ["clip ", "clipboard ", "klip ", "papan klip "].iter().find_map(|w| asked.strip_prefix(w)).map(str::to_string).or_else(|| (only == "clip" || matches!(asked.as_str(), "clip" | "clipboard" | "papan klip")).then(|| if only == "clip" { asked.clone() } else { String::new() }));
        let otherwise = said_otherwise(&asked);
        // How well it fits, by its name or by what it is for, as it was typed or in the words of this computer.
        let worth = |name: &str, words: &str, kindly: bool| {
            let one = |a: &str| fits(name, a, kindly).max(if words.is_empty() { 0 } else if a.len() < 3 { 0 } else {
                // Of the words that it is found by, each has to begin with what was typed.
                let mut all = 0;
                for t in a.split(' ') { let s = words.split(' ').chain(name.split(' ')).map(|w| if w == t { 590 } else if t.len() > 1 && w.starts_with(t) { 540 } else if kindly && text::slipped(w, t).is_some() { 320 } else { 0 }).max().unwrap_or(0); if s == 0 { all = 0; break } all = if all == 0 { s } else { all.min(s) } }
                all
            });
            one(&asked).max(otherwise.as_deref().map_or(0, |o| one(o) - 25))
        };
        if let Some(words) = clip_only {
            for (i, c) in shelf.clips.iter().enumerate() {
                let s = if words.is_empty() { 900 } else { fits(&c.plain, &words, false) };
                if s > 0 { hits.push(Hit { score: 1300 - if words.is_empty() { i as i32 } else { 900 - s }, v: of_clip(c) }) }
            }
            return self.told(q, hits, Some("clip"), None);
        }
        if sign_only {
            let asked = asked.trim();
            // Slips of the finger are only looked for when nothing is written like that.
            let kindly = !shelf.signs.iter().any(|s| worth(&s.plain, "", false) > 0);
            for s in &shelf.signs { let w = if asked.is_empty() { 500 } else { worth(&s.plain, "", kindly) }; if w > 0 { hits.push(Hit { score: w + self.habits.bonus(&format!("sign:{}", s.sign), asked, now), v: of_sign(s) }) } }
            return self.told(q, hits, Some("sign"), None);
        }
        let mut named = 0; // how well a program is called that
        for t in self.things.iter().filter(|t| only.is_empty() || t.kind == only) {
            // What was chosen for these letters before is meant by them, also where its name does not say so.
            let s = worth(&t.plain, &t.words, true).max(if self.habits.means(&asked, &t.id) { 540 } else { 0 });
            let s = if t.kind == "app" { CALLED.iter().filter(|(own, _)| *own == t.plain).map(|(_, other)| fits(other, &asked, false) - 20).fold(s, i32::max) } else { s };
            if t.kind == "app" && s > 850 && asked.len() >= 3 { named = named.max(s + rule("app").1) }
            if s > 0 { hits.push(Hit { score: s + rule(&t.kind).1 + self.habits.bonus(&t.id, &asked, now), v: Self::of_thing(t) }) }
        }
        if only.is_empty() || only == "page" {
            for p in &shelf.pages {
                let s = worth(&p.plain, &p.words, true);
                let id = format!("page:{}", if p.place == "Constants" { p.page.clone() } else { format!("{}/{}", p.page, p.title) });
                if s > 0 { let top = if p.place == "Constants" { 25 } else { 0 }; hits.push(Hit { score: s + rule("page").1 + top + self.habits.bonus(&id, &asked, now), v: json!({ "id": id, "kind": "page", "title": p.title, "note": p.place, "page": p.page }) }) }
            }
        }
        if (only.is_empty() && asked.len() >= 2) || only == "file" || only == "folder" {
            for f in shelf.files.find(&asked, if only == "folder" { "folder" } else { "" }, if only.is_empty() { 14 } else { 60 }, now, |id| self.habits.bonus(id, &asked, now)) { let by = rule(if f.folder { "folder" } else { "file" }).1; let score = f.score + by;
                // The name of a program means the program, however often a file with such a name was opened, by a slip or not.
                hits.push(Hit { score: if named > 0 { score.min(named - 1) } else { score }, v: self.of_file(&f) }) }
        }
        let mut answer = None;
        if only.is_empty() {
            if asked.len() >= 3 {
                for s in &shelf.signs { let w = worth(&s.plain, "", false); if w > 690 { hits.push(Hit { score: w + rule("sign").1 - s.plain.len() as i32 + self.habits.bonus(&format!("sign:{}", s.sign), &asked, now), v: of_sign(s) }) } }
                for c in shelf.clips.iter() { let w = fits(&c.plain, &asked, false); if w > 0 { hits.push(Hit { score: w.min(700) + rule("clip").1, v: of_clip(c) }) } }
            }
            self.orders(q, &mut hits);
            answer = self.answer(q, now);
            if let Some(s) = when::timer(q.trim().to_lowercase().as_str()) { let (h, m, r) = (s / 3600, s / 60 % 60, s % 60); let said = [(h, "h"), (m, "min"), (r, "s")].iter().filter(|(n, _)| *n > 0).map(|(n, u)| format!("{n} {u}")).collect::<Vec<_>>().join(" "); hits.push(Hit { score: 1250, v: json!({ "id": format!("timer:{s}"), "kind": "do", "title": format!("Timer for {said}"), "note": "Rings when it is over", "glyph": "clock" }) }) }
            // "note buy milk": what is called that comes before it, so that a file with such a name is still found.
            if let Some(words) = note(q) { hits.push(Hit { score: 850, v: json!({ "id": format!("note:{words}"), "kind": "do", "title": format!("Note “{words}”"), "note": "Adds it to your notes", "glyph": "pencil" }) }) }
            if let Some(r) = remind::remind(q, now) { hits.push(Hit { score: 1250, v: json!({ "id": format!("remind:{}|{}|{}", r.at, r.every, r.what), "kind": "do", "title": format!("Remind me: {}", r.what), "note": r.note, "glyph": "bell" }) }) }
            if let Some(u) = address(q.trim()) { hits.push(Hit { score: 1100, v: json!({ "id": format!("web:{u}"), "kind": "web", "title": format!("Open {}", q.trim()), "note": u, "glyph": "globe" }) }) }
        }
        self.told(q, hits, (!only.is_empty()).then_some(only), answer)
    }

    /// The best one first, then what it belongs with, kind by kind; those that have the best of their kind come first.
    fn told(&self, q: &str, mut hits: Vec<Hit>, only: Option<&str>, answer: Option<Value>) -> Value {
        hits.sort_by(|a, b| b.score.cmp(&a.score).then_with(|| a.v["title"].as_str().unwrap_or("").len().cmp(&b.v["title"].as_str().unwrap_or("").len())).then_with(|| a.v["title"].as_str().cmp(&b.v["title"].as_str())));
        let best = hits.first().map_or(0, |h| h.score);
        let mut seen: HashMap<String, usize> = HashMap::new();
        let mut kinds: Vec<String> = Vec::new();
        let mut out: Vec<Value> = Vec::new();
        for h in hits {
            let kind = h.v["kind"].as_str().unwrap_or("").to_string();
            let n = seen.entry(kind.clone()).or_default();
            // What fits far worse than the best is noise, unless it was asked for.
            if only.is_none() && (*n >= rule(&kind).0 || h.score < best - 560 || best > 850 && h.score < 480) || *n >= 60 { continue }
            *n += 1;
            if !kinds.contains(&kind) { kinds.push(kind) }
            out.push(h.v);
        }
        let top = if out.is_empty() { None } else { Some(out.remove(0)) };
        out.sort_by_key(|v| kinds.iter().position(|k| k.as_str() == v["kind"].as_str().unwrap_or("")));
        let mut all: Vec<Value> = top.into_iter().collect();
        all.extend(out);
        let words = q.trim();
        if only.is_none() {
            all.push(json!({ "id": format!("ask:{words}"), "kind": "web", "title": format!("Ask Dynio “{words}”"), "note": "The assistant of this computer", "glyph": "sparkles" }));
            all.push(json!({ "id": format!("web:https://www.google.com/search?q={}", coded(words)), "kind": "web", "title": format!("Search the web for “{words}”"), "note": "In your browser", "glyph": "globe" }));
        }
        json!({ "answer": answer, "hits": all, "best": best })
    }

    /// Before anything is typed: what one usually wants at this time of the day, and what was opened last.
    fn before(&self, shelf: &Shelf, now: i64, hour: i64, only: &str) -> Vec<Value> {
        let by: HashMap<&str, &Thing> = self.things.iter().map(|t| (t.id.as_str(), t)).collect();
        match only {
            "file" | "folder" => files::recent(&self.share, 30).iter().filter_map(|p| { let m = std::fs::metadata(p).ok()?; use std::os::unix::fs::MetadataExt; Some(files::Found { name: p.file_name()?.to_str()?.into(), folder: m.is_dir(), score: 0, changed: m.mtime(), size: m.len(), path: p.clone() }) }).filter(|f| only == "file" || f.folder).map(|f| self.of_file(&f)).collect(),
            "clip" => shelf.clips.iter().take(60).map(of_clip).collect(),
            "sign" => { let used = self.habits.usual(now, hour, |i| i.starts_with("sign:")); let first = used.iter().filter_map(|i| shelf.signs.iter().find(|s| s.sign == i[5..])); first.chain(shelf.signs.iter().filter(|s| !used.iter().any(|i| i[5..] == s.sign))).take(160).map(of_sign).collect() }
            "page" => shelf.pages.iter().filter(|p| p.place == "Constants").map(|p| json!({ "id": format!("page:{}", p.page), "kind": "page", "title": p.title, "note": p.place, "page": p.page })).collect(),
            "window" | "do" => self.things.iter().filter(|t| t.kind == only).map(Self::of_thing).collect(),
            _ => self.habits.usual(now, hour, |i| by.contains_key(i)).iter().take(7).filter_map(|i| by.get(i.as_str())).map(|t| Self::of_thing(t)).collect(),
        }
    }

    fn commands(&mut self, begun: &str) -> Vec<Value> {
        if self.programs.is_empty() { self.programs = lists::programs() }
        let one = |c: &str, note: &str| json!({ "id": format!("run:{c}"), "kind": "run", "title": c, "note": note, "glyph": "square-terminal" });
        let mut all: Vec<Value> = if begun.is_empty() { Vec::new() } else { vec![one(begun, "Run it and read the answer here")] };
        all.extend(self.habits.commands.iter().filter(|c| c.as_str() != begun && c.contains(begun)).take(8).map(|c| one(c, "Ran before")));
        if !begun.is_empty() && !begun.contains(' ') { let at = self.programs.partition_point(|p| p.as_str() < begun); all.extend(self.programs[at..].iter().take_while(|p| p.starts_with(begun)).filter(|p| p.as_str() != begun).take(8).map(|p| one(p, "Program"))) }
        all
    }
}
fn note(q: &str) -> Option<String> {
    let (verb, words) = q.trim().split_once(char::is_whitespace)?;
    (["note", "catat"].contains(&verb.to_lowercase().trim_end_matches(':')) && !words.trim().is_empty()).then(|| words.split_whitespace().collect::<Vec<_>>().join(" "))
}
fn of_sign(s: &lists::Sign) -> Value { json!({ "id": format!("sign:{}", s.sign), "kind": "sign", "title": s.name, "note": "", "sign": s.sign }) }
fn of_clip(c: &lists::Clip) -> Value { json!({ "id": format!("clip:{}", c.id), "kind": "clip", "title": c.text, "note": "Copied before", "glyph": "clipboard" }) }

fn main() {
    let out = Arc::new(Mutex::new(std::io::stdout()));
    let tell = { let out = out.clone(); move |v: Value| { let mut o = out.lock().unwrap_or_else(|e| e.into_inner()); if writeln!(o, "{v}").and_then(|()| o.flush()).is_err() { std::process::exit(0) } } };
    let home = PathBuf::from(std::env::var_os("HOME").unwrap_or("/".into()));
    let of = |name: &str, usual: &str| std::env::var_os(name).filter(|v| !v.is_empty()).map_or_else(|| home.join(usual), PathBuf::from);
    let (share, state) = (of("XDG_DATA_HOME", ".local/share"), of("XDG_STATE_HOME", ".local/state"));
    let island = std::env::var("HORIZON_ISLAND").unwrap_or("/usr/share/dynos/dynoshell".into());
    let shelf = Arc::new(RwLock::new(Shelf::default()));
    {
        let (shelf, home, tell) = (shelf.clone(), home.clone(), tell.clone());
        thread::spawn(move || {
            // What is quick first: each comes into the shelf as soon as it is there.
            let put = |f: &mut dyn FnMut(&mut Shelf)| f(&mut shelf.write().unwrap_or_else(|e| e.into_inner()));
            let (mut pages, mut signs) = (lists::pages(&island), lists::signs(&island));
            put(&mut |s| { s.pages = std::mem::take(&mut pages); s.signs = std::mem::take(&mut signs) });
            let mut clips = lists::clips();
            put(&mut |s| s.clips = std::mem::take(&mut clips));
            let mut all = files::Files::read(&home);
            let n = all.count();
            put(&mut |s| { s.files = std::mem::take(&mut all); s.ready = true });
            tell(json!({ "ready": n }));
        });
    }
    let mut mind = Mind { habits: habit::Habits::read(state.join("dynos/horizon.json")), home, share, things: Vec::new(), shelf, zones: when::Zones::read(), programs: Vec::new(), run: runs::Run::default() };
    for line in std::io::stdin().lock().lines() {
        let Ok(line) = line else { break };
        let Ok(v) = serde_json::from_str::<Value>(&line) else { continue };
        let text = |name: &str| v[name].as_str().unwrap_or("").to_string();
        match v["do"].as_str().unwrap_or("") {
            "know" => mind.things = v["things"].as_array().into_iter().flatten().map(|t| { let s = |n: &str| t[n].as_str().unwrap_or("").to_string(); Thing { id: s("id"), kind: s("kind"), plain: plain(&s("title")), words: plain(&format!("{} {}", s("words"), if t["kind"] == "window" { s("note") } else { String::new() })), title: s("title"), note: s("note"), on: t["on"].as_bool().unwrap_or(false) } }).collect(),
            "find" => { let q: String = text("q").chars().take(300).collect(); let mut r = mind.find(&q, &text("only")); r["n"] = v["n"].clone(); r["q"] = json!(q); tell(r) }
            "used" => { let t = now(); mind.habits.used(&text("id"), &plain(&text("q")), t, when::hour(t)) }
            "run" => { let (q, tell) = (text("q"), tell.clone()); if !q.trim().is_empty() { mind.habits.ran(q.trim()); let home = mind.home.display().to_string(); let said = q.clone(); mind.run.start(&q, &home, move |t, done, code| tell(json!({ "run": { "q": said, "text": t, "done": done, "code": code } }))) } }
            "stop" => mind.run.stop(),
            "clip" => { let id = text("id"); thread::spawn(move || lists::copy_again(&id)); }
            _ => {}
        }
    }
    mind.run.stop();
}

#[cfg(test)]
mod tests {
    use super::*;
    fn mind() -> Mind {
        let t = |id: &str, kind: &str, title: &str, words: &str, on: bool| Thing { id: id.into(), kind: kind.into(), title: title.into(), note: String::new(), plain: plain(title), words: plain(words), on };
        let dir = std::env::temp_dir().join(format!("horizon-mind-{}-{:?}", std::process::id(), thread::current().id()));
        Mind { home: dir.clone(), share: dir.clone(), habits: habit::Habits::read(dir.join("h.json")), shelf: Arc::default(), zones: when::Zones::read(), programs: vec!["df".into(), "dfu".into(), "ls".into()], run: runs::Run::default(), things: vec![
            t("app:firefox", "app", "Firefox", "web browser internet", true), t("app:sigma", "app", "Sigma", "calculator sums", false), t("app:vault", "app", "Vault", "files finder folders", true), t("do:restart", "do", "Restart…", "reboot", false), t("do:dark", "do", "Dark Mode", "light appearance night", false), t("window:0x1", "window", "Holiday plans", "Firefox", false)] }
    }
    fn ids(m: &mut Mind, q: &str) -> Vec<String> { m.find(q, "")["hits"].as_array().unwrap().iter().map(|h| h["id"].as_str().unwrap().to_string()).collect() }

    #[test]
    fn the_first_one_is_meant() {
        let mut m = mind();
        for (q, id) in [("fire", "app:firefox"), ("frefox", "app:firefox"), ("browser", "app:firefox"), ("peramban", "app:firefox"), ("kalkulator", "app:sigma"), ("mulai ulang", "do:restart"), ("mode gelap", "do:dark"), ("quit fire", "quit:firefox"), ("tutup firefox", "quit:firefox"), ("volume 40", "volume:40"), ("kecerahan 70%", "brightness:70"), ("timer 10 min", "timer:600"), ("note Buy  milk", "note:Buy milk"), ("catat: beli susu", "note:beli susu"), ("holiday", "window:0x1"), ("github.com/x", "web:https://github.com/x"), ("yt lo-fi", "web:https://www.youtube.com/results?search_query=lo-fi")] { assert_eq!(ids(&mut m, q)[0], id, "{q}") }
        assert!(!ids(&mut m, "quit sigma").contains(&"quit:sigma".to_string())); // it does not run
        assert!(ids(&mut m, "anything at all").iter().any(|i| i.starts_with("web:https://www.google.com/search?q=anything%20at%20all")));
    }
    #[test]
    fn it_answers() {
        let mut m = mind();
        for (q, a) in [("2+2", "4"), ("20% of 350", "70"), ("10 km in mi", "6.2137119 mi"), ("#f80", "#FF8800"), ("255 in hex", "0xFF")] { assert_eq!(m.find(q, "")["answer"]["title"], a, "{q}") }
        let said = m.find("remind me every weekday at 8 to call Mum | Dad", "");
        assert!(said["hits"][0]["id"].as_str().is_some_and(|i| i.starts_with("remind:") && i.ends_with("T08:00|weekdays|call Mum | Dad")), "{said}");
        for q in ["firefox", "7-zip", "", "a", ">1+1"] { assert!(m.find(q, "")["answer"].is_null(), "{q}") }
    }
    #[test]
    fn a_program_comes_before_a_file() {
        let mut m = mind();
        let t = |id: &str, title: &str| Thing { id: id.into(), kind: "app".into(), title: title.into(), note: String::new(), plain: plain(title), words: String::new(), on: false };
        m.things.push(t("app:chromium", "Chromium")); m.things.push(t("app:mail", "Thunderbird"));
        std::fs::create_dir_all(&m.home).unwrap();
        for f in ["chrome.manifest", "chromium.txt", "mail.svg"] { std::fs::write(m.home.join(f), "x").unwrap() }
        let found = files::Files::read(&m.home); m.shelf.write().unwrap().files = found;
        let wrong = format!("file:{}", m.home.join("chrome.manifest").display());
        for _ in 0..5 { m.habits.used(&wrong, "chrome", now(), 9) }
        for (q, id) in [("chrome", "app:chromium"), ("chrom", "app:chromium"), ("chromium", "app:chromium"), ("google chrome", "app:chromium"), ("mail", "app:mail")] { assert_eq!(ids(&mut m, q)[0], id, "{q}") }
        assert!(ids(&mut m, "chrome").contains(&wrong)); // it is still there
        assert_eq!(ids(&mut m, "chrome.manifest")[0], wrong);
        let _ = std::fs::remove_dir_all(&m.home);
    }
    #[test]
    fn it_learns() {
        let mut m = mind();
        for _ in 0..3 { m.habits.used("app:vault", "fi", now(), 9) }
        assert_eq!(ids(&mut m, "fi")[0], "app:vault"); assert_eq!(ids(&mut m, "")[0], "app:vault");
        let _ = std::fs::remove_dir_all(&m.home);
    }
    #[test]
    fn commands_and_addresses() {
        let mut m = mind();
        assert_eq!(ids(&mut m, ">df"), ["run:df", "run:dfu"]); assert!(ids(&mut m, ">").is_empty());
        for no in ["file.txt", "a.b", "hello", "1.5", "..com", "two words.com", "x:y.com"] { assert!(address(no).is_none(), "{no}") }
        assert_eq!(address("localhost:3000").unwrap(), "http://localhost:3000"); assert_eq!(address("192.168.1.1").unwrap(), "http://192.168.1.1");
    }
    #[test]
    fn nothing_typed_breaks_it() {
        let mut m = mind();
        for q in ["é", "😀", "日本", "((", ">", ":", "/", "~", "~/é", "%", "#", "1e999", "9999999999999999999999 in hex", "in", " in ", "0x", "-", "- -", "timer ", "quit ", "10 km in ", "\u{0}", "a\tb", "ß", "İstanbul time", "3pm  in  tokyo", "1/1/1", "12 in in in in"] { for only in ["", "app", "file", "sign", "clip", "page"] { m.find(q, only); } }
    }
}
