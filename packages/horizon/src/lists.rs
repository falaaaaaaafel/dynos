//! Lists that other parts of dynOS have already: the signs of the input popup, the pages of Constants, what was copied, the programs.

use crate::text::plain;
use std::{fs, io::Write, process::{Command, Stdio}};

/// What stands between the quotes behind `name` in one line of a list in JavaScript.
fn said<'a>(line: &'a str, name: &str) -> Option<&'a str> {
    let at = line.find(&format!("{name}: \"")).map(|i| i + name.len() + 3).or_else(|| line.find(&format!("\"{name}\": \"")).map(|i| i + name.len() + 5))?;
    line[at..].split('"').next()
}

pub struct Sign { pub sign: String, pub name: String, pub plain: String }

/// The skin tones are left out: each of them would fill half a page with the same.
pub fn signs(island: &str) -> Vec<Sign> {
    let text = fs::read_to_string(format!("{island}/components/data/EmojiData.js")).unwrap_or_default();
    let (mut out, mut sign) = (Vec::with_capacity(4000), String::new());
    for line in text.lines() {
        if let Some(s) = said(line, "emoji") { sign = s.to_string() }
        else if let (Some(name), false) = (said(line, "name"), sign.is_empty()) { let s = std::mem::take(&mut sign); if !s.chars().any(|c| ('\u{1F3FB}'..='\u{1F3FF}').contains(&c)) { out.push(Sign { sign: s, name: name.to_string(), plain: plain(name) }) } }
    }
    #[rustfmt::skip]
    let more = [("→", "arrow right"), ("←", "arrow left"), ("↑", "arrow up"), ("↓", "arrow down"), ("⌘", "command key"), ("⌥", "option key"), ("⇧", "shift key"), ("⌃", "control key"), ("⎋", "escape key"), ("⏎", "return key"), ("⌫", "delete key"), ("€", "euro"), ("£", "pound sterling"), ("¥", "yen"), ("₿", "bitcoin"), ("©", "copyright"), ("®", "registered"), ("™", "trademark"), ("°", "degree"), ("±", "plus minus"), ("×", "times multiply"), ("÷", "divide"), ("≈", "almost equal"), ("≠", "not equal"), ("≤", "less or equal"), ("≥", "greater or equal"), ("∞", "infinity"), ("√", "square root"), ("π", "pi"), ("Ω", "omega ohm"), ("µ", "micro"), ("∑", "sum"), ("∆", "delta"), ("½", "one half"), ("¼", "one quarter"), ("²", "squared"), ("³", "cubed"), ("…", "ellipsis"), ("–", "en dash"), ("—", "em dash"), ("•", "bullet"), ("§", "section"), ("¶", "paragraph"), ("✓", "check mark"), ("✗", "cross mark")];
    out.extend(more.map(|(s, n)| Sign { sign: s.into(), name: n.into(), plain: plain(n) }));
    out.shrink_to_fit();
    out
}

pub struct Page { pub page: String, pub title: String, pub place: String, pub plain: String, pub words: String }

/// The pages of Constants and what is on them (SettingsCatalog.js, Places.js).
pub fn pages(island: &str) -> Vec<Page> {
    let at = format!("{island}/components/settings");
    let (places, entries) = (fs::read_to_string(format!("{at}/Places.js")).unwrap_or_default(), ["SettingsCatalog.js", "PlaceEntries.js"].map(|f| fs::read_to_string(format!("{at}/{f}")).unwrap_or_default()));
    let mut out: Vec<Page> = Vec::new();
    let lines: Vec<&str> = places.lines().collect();
    for (i, line) in lines.iter().enumerate() {
        let (Some(id), Some(label)) = (said(line, "{ id").or_else(|| said(line, " id")), said(line, "label")) else { continue };
        let words = said(line, "words").or_else(|| lines.get(i + 1).filter(|l| !l.contains("id: \"")).and_then(|l| said(l, "words"))).unwrap_or("");
        out.push(Page { page: id.into(), title: label.into(), place: "Constants".into(), plain: plain(label), words: plain(words) });
    }
    let named = |id: &str, all: &[Page]| all.iter().find(|p| p.page == id && p.place == "Constants").map_or("Constants".to_string(), |p| format!("Constants › {}", p.title));
    for text in entries {
        for line in text.lines() {
            let (Some(page), Some(title)) = (said(line, "page"), said(line, "title")) else { continue };
            if out.iter().any(|p| p.page == page && p.title == title) { continue }
            let place = named(page, &out);
            out.push(Page { page: page.into(), title: title.into(), place, plain: plain(title), words: plain(said(line, "keywords").unwrap_or("")) });
        }
    }
    out
}

pub struct Clip { pub id: String, pub text: String, pub plain: String }

pub fn clips() -> Vec<Clip> {
    let Ok(out) = Command::new("cliphist").arg("list").stdin(Stdio::null()).stderr(Stdio::null()).output() else { return Vec::new() };
    String::from_utf8_lossy(&out.stdout).lines().take(300).filter_map(|l| {
        let (id, text) = l.split_once('\t')?;
        let text: String = text.trim().chars().take(300).collect();
        (id.bytes().all(|c| c.is_ascii_digit()) && !text.is_empty()).then(|| Clip { id: id.into(), plain: plain(&text), text })
    }).collect()
}
/// It is the newest again.
pub fn copy_again(id: &str) {
    if id.is_empty() || !id.bytes().all(|c| c.is_ascii_digit()) { return }
    let Ok(what) = Command::new("cliphist").args(["decode", id]).stdin(Stdio::null()).output() else { return };
    let Ok(mut to) = Command::new("wl-copy").stdin(Stdio::piped()).stdout(Stdio::null()).stderr(Stdio::null()).spawn() else { return };
    if let Some(mut pipe) = to.stdin.take() { let _ = pipe.write_all(&what.stdout); }
    let _ = to.wait();
}

pub fn programs() -> Vec<String> {
    let mut all: Vec<String> = std::env::var("PATH").unwrap_or_default().split(':').filter(|d| d.starts_with("/usr")).flat_map(|d| fs::read_dir(d).into_iter().flatten().flatten()).filter_map(|e| e.file_name().into_string().ok()).collect();
    all.sort_unstable();
    all.dedup();
    all
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn what_a_line_says() {
        assert_eq!(said(r#"    { page: "wifi", title: "Join a network", keywords: "connect" },"#, "title"), Some("Join a network"));
        assert_eq!(said(r#"    "name": "grinning face","#, "name"), Some("grinning face"));
        assert_eq!(said("nothing", "page"), None);
    }
    /// With the island of this computer, or of the repo that is being built: HORIZON_ISLAND.
    #[test]
    fn the_lists_of_the_island() {
        let Ok(island) = std::env::var("HORIZON_ISLAND") else { return };
        let (s, p) = (signs(&island), pages(&island));
        assert!(s.len() > 3000 && s.iter().any(|s| s.sign == "🔥" && s.name == "fire"), "{}", s.len());
        assert!(p.len() > 300 && p.iter().any(|p| p.page == "wallpaper" && p.title == "Shuffle") && p.iter().any(|p| p.title == "Sound" && p.place == "Constants"), "{}", p.len());
        assert!(p.iter().all(|p| !p.page.is_empty() && !p.title.is_empty()));
    }
}
