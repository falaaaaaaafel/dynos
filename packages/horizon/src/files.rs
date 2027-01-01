//! The names of all files at home, small enough to be read anew whenever Horizon opens. Hidden folders and those that programs fill are left out.

use crate::text::{fits, plain};
use std::{fs, os::unix::fs::MetadataExt, path::{Path, PathBuf}};

const MOST: usize = 400_000;
const DEEP: usize = 14;
const FILLED: &[&str] = &["node_modules", "target", "__pycache__", "venv", "build", "dist", "vendor", "lost+found"];

struct Entry { dir: u32, name: (u32, u16), plain: (u32, u16), folder: bool }

#[derive(Default)]
pub struct Files { dirs: Vec<PathBuf>, all: Vec<Entry>, names: String, plains: String }

pub struct Found { pub path: PathBuf, pub name: String, pub folder: bool, pub score: i32, pub changed: i64, pub size: u64 }

/// What a word means that is not in the name: "foto" finds a .jpg.
pub fn endings(word: &str) -> &'static [&'static str] {
    match word {
        "photo" | "photos" | "image" | "images" | "picture" | "pictures" | "foto" | "gambar" => &["jpg", "jpeg", "png", "heic", "webp", "gif", "tif", "tiff", "svg", "avif", "raw", "dng"],
        "video" | "videos" | "movie" | "film" => &["mp4", "mkv", "mov", "webm", "avi", "m4v"],
        "music" | "song" | "audio" | "musik" | "lagu" => &["mp3", "flac", "m4a", "ogg", "opus", "wav", "aac"],
        "document" | "documents" | "dokumen" | "doc" => &["pdf", "doc", "docx", "odt", "txt", "md", "rtf", "pages"],
        "spreadsheet" | "excel" | "sheet" => &["xls", "xlsx", "ods", "csv", "numbers"],
        "slides" | "presentation" | "presentasi" | "powerpoint" => &["ppt", "pptx", "odp", "key"],
        "archive" | "arsip" | "zip" => &["zip", "tar", "gz", "xz", "zst", "7z", "rar"],
        "pdf" => &["pdf"],
        _ => &[],
    }
}

impl Files {
    pub fn read(home: &Path) -> Files {
        let mut f = Files::default();
        let Some(device) = fs::metadata(home).map(|m| m.dev()).ok() else { return f };
        f.dirs.push(home.to_path_buf());
        let (mut at, mut ends) = (0, vec![0usize]); // in breadth: what lies near comes first
        while at < f.dirs.len() && f.all.len() < MOST {
            let (dir, deep) = (f.dirs[at].clone(), ends[at]);
            for e in fs::read_dir(&dir).into_iter().flatten().flatten() {
                let name = e.file_name();
                let Some(name) = name.to_str() else { continue };
                if name.starts_with('.') || name.len() > 255 { continue }
                let Ok(kind) = e.file_type() else { continue };
                let folder = kind.is_dir();
                let p = plain(name);
                if p.len() > 1000 { continue }
                let entry = Entry { dir: at as u32, name: (f.names.len() as u32, name.len() as u16), plain: (f.plains.len() as u32, p.len() as u16), folder };
                f.names += name;
                f.plains += &p;
                f.all.push(entry);
                if folder && deep < DEEP && !FILLED.contains(&name) && e.metadata().is_ok_and(|m| m.dev() == device) { f.dirs.push(dir.join(name)); ends.push(deep + 1) }
            }
            at += 1;
        }
        f.all.shrink_to_fit(); f.names.shrink_to_fit(); f.plains.shrink_to_fit();
        f
    }
    fn name(&self, e: &Entry) -> &str { &self.names[e.name.0 as usize..][..e.name.1 as usize] }
    fn plain(&self, e: &Entry) -> &str { &self.plains[e.plain.0 as usize..][..e.plain.1 as usize] }

    pub fn find(&self, asked: &str, kind: &str, most: usize, now: i64, bonus: impl Fn(&str) -> i32) -> Vec<Found> {
        // A word that says what sort of file it is may be missing in the name, if there is another word.
        let words: Vec<&str> = asked.split(' ').filter(|w| !w.is_empty()).collect();
        let (sorts, rest): (Vec<&str>, Vec<&str>) = words.iter().partition(|w| !endings(w).is_empty());
        let rest = rest.join(" ");
        let fits_kind = |e: &Entry, p: &str| match kind { "" => true, "folder" => e.folder, k => !e.folder && p.rsplit(' ').next().is_some_and(|x| endings(k).contains(&x)) };
        let look = |kindly: bool| {
            let mut best: Vec<(i32, &Entry)> = Vec::new();
            for e in &self.all {
                let p = self.plain(e);
                if !fits_kind(e, p) { continue }
                let mut s = fits(p, asked, kindly);
                // Its name as it is called, without the ending: report.pdf is "report".
                if s > 0 && !e.folder && p.len() > asked.len() && p.starts_with(asked) && !p[asked.len()..].trim_start().contains(' ') && p.as_bytes()[asked.len()] == b' ' { s = 970 }
                if s == 0 && !sorts.is_empty() && !e.folder && p.rsplit(' ').next().is_some_and(|x| sorts.iter().all(|w| endings(w).contains(&x))) { s = if rest.is_empty() { 300 } else { fits(p, &rest, kindly) * 9 / 10 } }
                if s > 0 { best.push((s - self.dirs[e.dir as usize].components().count().min(20) as i32 * 4, e)) }
            }
            best
        };
        let mut best = look(false);
        if best.is_empty() && asked.len() >= 4 { best = look(true) }
        best.sort_by(|a, b| b.0.cmp(&a.0).then_with(|| a.1.name.1.cmp(&b.1.name.1)));
        best.truncate(most.max(80)); // only of these it is looked up when they changed
        let mut found: Vec<Found> = best.into_iter().filter_map(|(s, e)| {
            let path = self.dirs[e.dir as usize].join(self.name(e));
            let m = fs::symlink_metadata(&path).ok()?; // it may be gone by now
            let age = now - m.mtime();
            let new = match age { ..86400 => 70, ..604800 => 45, ..2678400 => 20, _ => 0 };
            let extra = bonus(&format!("file:{}", path.display()));
            Some(Found { name: self.name(e).to_string(), folder: e.folder, score: s + new + extra, changed: m.mtime(), size: m.len(), path })
        }).collect();
        found.sort_by(|a, b| b.score.cmp(&a.score).then(b.changed.cmp(&a.changed)));
        found.truncate(most);
        found
    }
    pub fn count(&self) -> usize { self.all.len() }
}

/// What lies in a folder, for a path that is being typed: ~/Doc.
pub fn along(typed: &str, home: &Path, most: usize) -> Option<Vec<Found>> {
    let full = if typed == "~" { format!("{}/", home.display()) } else if let Some(r) = typed.strip_prefix("~/") { format!("{}/{r}", home.display()) } else if typed.starts_with('/') { typed.to_string() } else { return None };
    let (dir, begun) = full.rsplit_once('/')?;
    let dir = if dir.is_empty() { "/" } else { dir };
    let low = begun.to_lowercase();
    let mut all: Vec<Found> = fs::read_dir(dir).ok()?.flatten().filter_map(|e| {
        let name = e.file_name().to_str()?.to_string();
        if !name.to_lowercase().starts_with(&low) || name.starts_with('.') && !low.starts_with('.') { return None }
        let m = fs::metadata(e.path()).ok()?;
        Some(Found { folder: m.is_dir(), score: 900, changed: m.mtime(), size: m.len(), path: e.path(), name })
    }).collect();
    all.sort_by(|a, b| b.folder.cmp(&a.folder).then_with(|| a.name.to_lowercase().cmp(&b.name.to_lowercase())));
    all.truncate(most);
    Some(all)
}

/// What was opened last in any app, the newest first (recently-used.xbel of the desktop).
pub fn recent(share: &Path, most: usize) -> Vec<PathBuf> {
    let text = fs::read_to_string(share.join("recently-used.xbel")).unwrap_or_default();
    let value = |tag: &str, name: &str| { let at = tag.find(&format!(" {name}=\""))? + name.len() + 3; Some(tag[at..].split('"').next()?.to_string()) };
    let mut all: Vec<(String, PathBuf)> = text.split("<bookmark ").skip(1).filter_map(|t| {
        let tag = format!(" {}", t.split('>').next()?);
        let path = unescape(&value(&tag, "href")?.strip_prefix("file://")?.replace("&amp;", "&").replace("&apos;", "'"));
        Some((value(&tag, "modified").or_else(|| value(&tag, "visited"))?, PathBuf::from(path)))
    }).collect();
    all.sort_by(|a, b| b.0.cmp(&a.0));
    all.into_iter().map(|(_, p)| p).filter(|p| p.exists() && !p.components().any(|c| c.as_os_str().to_str().is_some_and(|s| s.starts_with('.')))).take(most).collect()
}
fn unescape(text: &str) -> String {
    let (b, mut out, mut i) = (text.as_bytes(), Vec::new(), 0);
    while i < b.len() {
        match (b[i], b.get(i + 1..i + 3).and_then(|h| std::str::from_utf8(h).ok()).and_then(|h| u8::from_str_radix(h, 16).ok())) { (b'%', Some(v)) => { out.push(v); i += 3 } (c, _) => { out.push(c); i += 1 } }
    }
    String::from_utf8_lossy(&out).into_owned()
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn a_home() {
        let home = std::env::temp_dir().join(format!("horizon-files-{}", std::process::id()));
        for d in ["Documents/Work/Deep", ".secret", "node_modules/x", "Pictures"] { fs::create_dir_all(home.join(d)).unwrap() }
        for f in ["Documents/Annual Report 2026.pdf", "Documents/Work/report.txt", "Documents/Work/Deep/old_report_notes.md", ".secret/report.pdf", "node_modules/x/report.js", "Pictures/holiday.jpg", "Pictures/Café 日本.png"] { fs::write(home.join(f), b"x").unwrap() }
        let files = Files::read(&home);
        let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_secs() as i64;
        let find = |q: &str, k: &str| files.find(&plain(q), k, 10, now, |_| 0).into_iter().map(|f| f.name).collect::<Vec<_>>();
        assert_eq!(find("report", ""), ["report.txt", "Annual Report 2026.pdf", "old_report_notes.md"]);
        assert_eq!(find("report pdf", ""), ["Annual Report 2026.pdf"]); assert_eq!(find("report.txt", ""), ["report.txt"]);
        assert_eq!(find("holiday foto", ""), ["holiday.jpg"]); assert_eq!(find("holidya", ""), ["holiday.jpg"]); assert_eq!(find("cafe", ""), ["Café 日本.png"]); assert_eq!(find("work", "folder"), ["Work"]); assert!(find("zzzz", "").is_empty());
        fs::remove_file(home.join("Pictures/holiday.jpg")).unwrap(); assert!(find("holiday", "").is_empty());
        let names = |t: &str| along(t, &home, 10).unwrap().into_iter().map(|f| f.name).collect::<Vec<_>>();
        assert_eq!(names("~/Doc"), ["Documents"]); assert_eq!(names("~/"), ["Documents", "node_modules", "Pictures"]); assert!(along("doc", &home, 5).is_none());
        fs::write(home.join("recently-used.xbel"), format!("<xbel><bookmark href=\"file://{0}/Documents/Annual%20Report%202026.pdf\" added=\"1\" modified=\"2026-01-02\" visited=\"x\"><a/></bookmark><bookmark href=\"file://{0}/Documents/Work/report.txt\" modified=\"2026-01-03\"></bookmark><bookmark href=\"file:///gone\" modified=\"2027\"/></xbel>", home.display())).unwrap();
        assert_eq!(recent(&home, 5), [home.join("Documents/Work/report.txt"), home.join("Documents/Annual Report 2026.pdf")]);
        fs::remove_dir_all(&home).unwrap();
    }
}
