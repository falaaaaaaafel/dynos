//! Where files go that come in. Names are only names: no way out of Downloads, nothing that is there is overwritten, and nothing is
//! seen there before it is whole.

use crate::wire::{FileInfo, hidden, secret};
use std::collections::HashSet;
use std::ffi::CString;
use std::io;
use std::os::unix::ffi::OsStrExt;
use std::os::unix::fs::DirBuilderExt;
use std::path::{Path, PathBuf};

/// Stays free on the disk.
const SPARE: u64 = 200 << 20;
const MARK: &str = ".dynos-localsend-";

/// "photo.jpg" or "Holiday/day 1/photo.jpg". None when it is a way to somewhere else, or no name at all.
pub fn clean(name: &str) -> Option<String> {
    if name.len() > 4000 || name.starts_with(['/', '\\']) || name.contains('\0') {
        return None;
    }
    let mut parts = Vec::new();
    for part in name.split(['/', '\\']) {
        let mut part: String = part.chars().filter(|c| !hidden(*c)).collect::<String>().trim().to_string();
        match part.as_str() {
            "" | "." => continue,
            ".." => return None,
            _ => {}
        }
        // What lands in Downloads is seen there. Inside of a folder a name with a dot in front may be needed.
        if parts.is_empty() && part.starts_with('.') {
            part = part.trim_start_matches(['.', ' ']).to_string();
        }
        if part.is_empty() {
            return None;
        }
        parts.push(short(&part));
    }
    (!parts.is_empty() && parts.len() <= 32).then(|| parts.join("/"))
}

/// At most 240 bytes, with what is behind the last dot: room for a number is left.
fn short(name: &str) -> String {
    let (base, end) = halves(name);
    let most = 240usize.saturating_sub(end.len());
    let mut at = base.len().min(most);
    while !base.is_char_boundary(at) {
        at -= 1;
    }
    format!("{}{end}", &base[..at])
}

/// "photo" and ".jpg"
fn halves(name: &str) -> (&str, &str) {
    match name.rfind('.') {
        Some(at) if at > 0 && name.len() - at <= 24 => name.split_at(at),
        _ => (name, ""),
    }
}

fn numbered(name: &str, number: u32) -> String {
    let (base, end) = halves(name);
    if number < 2 { name.to_string() } else { format!("{base} {number}{end}") }
}

/// A name for each file of a question, no two the same. Err: one of them is not a name.
pub fn names<'a>(files: impl Iterator<Item = &'a FileInfo>) -> Option<Vec<String>> {
    let mut taken = HashSet::new();
    files
        .map(|file| {
            let name = clean(&file.file_name)?;
            let (folder, last) = name.rsplit_once('/').map_or((String::new(), name.as_str()), |(folder, last)| (format!("{folder}/"), last));
            (1..10_000).map(|number| format!("{folder}{}", numbered(last, number))).find(|name| taken.insert(name.clone()))
        })
        .collect()
}

/// The bytes that may still come onto the disk of `folder`.
pub fn room(folder: &Path) -> u64 {
    let Ok(at) = CString::new(folder.as_os_str().as_bytes()) else { return 0 };
    // SAFETY: a name that ends with zero, and a structure of the right size that the call fills.
    let about = unsafe {
        let mut about: libc::statvfs = std::mem::zeroed();
        if libc::statvfs(at.as_ptr(), &mut about) != 0 {
            return 0;
        }
        about
    };
    (about.f_bavail as u64).saturating_mul(about.f_frsize as u64).saturating_sub(SPARE)
}

/// The folder of one sharing while it is under way: in Downloads, so on the same disk, and not seen. It goes with this.
pub struct Work(PathBuf);

impl Work {
    pub fn new(downloads: &Path) -> io::Result<Work> {
        std::fs::create_dir_all(downloads)?;
        let at = downloads.join(format!("{MARK}{}", secret()));
        std::fs::DirBuilder::new().mode(0o700).create(&at)?;
        let work = Work(at);
        std::fs::create_dir(work.0.join("whole"))?;
        Ok(work)
    }

    /// A file that is being written
    pub fn part(&self, number: usize) -> PathBuf {
        self.0.join(format!("part-{number}"))
    }

    /// It is whole: it gets its name, still in here.
    pub fn keep(&self, number: usize, name: &str) -> io::Result<()> {
        let at = self.0.join("whole").join(name);
        std::fs::create_dir_all(at.parent().unwrap_or(&self.0))?;
        rename(&self.part(number), &at)
    }

    /// Puts what is whole into Downloads: a folder as one thing. What is made there.
    pub fn deliver(&self, downloads: &Path) -> io::Result<Vec<PathBuf>> {
        let mut made = Vec::new();
        let mut ready: Vec<_> = std::fs::read_dir(self.0.join("whole"))?.collect::<io::Result<_>>()?;
        ready.sort_by_key(|one| one.file_name());
        for one in ready {
            let name = one.file_name().to_string_lossy().into_owned();
            let mut number = 1;
            loop {
                let at = downloads.join(numbered(&name, number));
                match rename(&one.path(), &at) {
                    Ok(()) => break made.push(at),
                    Err(error) if error.kind() == io::ErrorKind::AlreadyExists && number < 100_000 => number += 1,
                    Err(error) => return Err(error),
                }
            }
        }
        Ok(made)
    }
}

impl Drop for Work {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// What a loss of power left behind. Only for the one program that receives, before it does.
pub fn sweep(downloads: &Path) {
    for one in std::fs::read_dir(downloads).into_iter().flatten().flatten() {
        let name = one.file_name();
        let ours = name.to_str().and_then(|name| name.strip_prefix(MARK)).is_some_and(|rest| rest.len() == 32 && rest.bytes().all(|b| b.is_ascii_hexdigit()));
        if ours && one.file_type().is_ok_and(|kind| kind.is_dir()) {
            let _ = std::fs::remove_dir_all(one.path());
        }
    }
}

/// Never over something that is there.
fn rename(from: &Path, to: &Path) -> io::Result<()> {
    let name = |at: &Path| CString::new(at.as_os_str().as_bytes()).map_err(|_| io::Error::from(io::ErrorKind::InvalidInput));
    let (from, to) = (name(from)?, name(to)?);
    // SAFETY: two names that end with zero and live until the call is over.
    match unsafe { libc::renameat2(libc::AT_FDCWD, from.as_ptr(), libc::AT_FDCWD, to.as_ptr(), libc::RENAME_NOREPLACE) } {
        0 => Ok(()),
        _ => Err(io::Error::last_os_error()),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::testing::Folder;

    fn file(name: &str) -> FileInfo {
        FileInfo { id: "1".into(), file_name: name.into(), size: 1, file_type: String::new(), sha256: None }
    }

    #[test]
    fn names_are_only_names() {
        for (given, want) in [
            ("photo.jpg", Some("photo.jpg")),
            ("Holiday/day 1/photo.jpg", Some("Holiday/day 1/photo.jpg")),
            ("a\\b.txt", Some("a/b.txt")),
            ("./a//b/./c", Some("a/b/c")),
            ("../../.bashrc", None),
            ("a/../../b", None),
            ("..\\b", None),
            ("/etc/passwd", None),
            ("\\\\server\\x", None),
            ("a\0b", None),
            ("", None),
            ("/", None),
            (".", None),
            ("...", None),
            (".bashrc", Some("bashrc")),
            ("project/.git/config", Some("project/.git/config")),
            ("gpj.\u{202e}exe", Some("gpj.exe")),
            ("a\nb\u{7}.txt", Some("ab.txt")),
            (" .. ", None),
            ("\u{200b}..\u{200b}/x", None),
            ("C:\\x.txt", Some("C:/x.txt")),
        ] {
            assert_eq!(clean(given).as_deref(), want, "{given:?}");
        }
        let long = clean(&format!("{}.jpeg", "é".repeat(400))).unwrap();
        assert!(long.len() <= 240 && long.ends_with("é.jpeg"), "{}", long.len());
        assert!(clean(&"a/".repeat(40)).is_none());
        assert!(clean(&"x".repeat(5000)).is_none());
    }

    #[test]
    fn two_of_one_name() {
        let all = [file("a.jpg"), file("a.jpg"), file("a 2.jpg"), file("b/a.jpg"), file("noend"), file("noend")];
        assert_eq!(names(all.iter()).unwrap(), ["a.jpg", "a 2.jpg", "a 2 2.jpg", "b/a.jpg", "noend", "noend 2"]);
        assert!(names([file("a"), file("../b")].iter()).is_none());
    }

    #[test]
    fn nothing_is_overwritten() {
        let folder = Folder::new();
        let downloads = folder.path().join("Downloads");
        let work = Work::new(&downloads).unwrap();
        std::fs::write(downloads.join("a.txt"), "old").unwrap();
        std::os::unix::fs::symlink("/nowhere", downloads.join("a 2.txt")).unwrap();
        std::fs::create_dir(downloads.join("Holiday")).unwrap();
        for (number, name) in ["a.txt", "Holiday/1.txt", "Holiday/deep/2.txt"].into_iter().enumerate() {
            std::fs::write(work.part(number), name).unwrap();
            work.keep(number, name).unwrap();
        }
        std::fs::write(work.part(9), "half").unwrap();
        let made = work.deliver(&downloads).unwrap();
        assert_eq!(made, [downloads.join("Holiday 2"), downloads.join("a 3.txt")]);
        assert_eq!(std::fs::read_to_string(downloads.join("a.txt")).unwrap(), "old");
        assert_eq!(std::fs::read_to_string(downloads.join("Holiday 2/deep/2.txt")).unwrap(), "Holiday/deep/2.txt");
        drop(work);
        assert_eq!(std::fs::read_dir(&downloads).unwrap().count(), 5);
    }

    #[test]
    fn leftovers_go() {
        let folder = Folder::new();
        let work = Work::new(folder.path()).unwrap();
        std::fs::write(work.part(0), "half").unwrap();
        std::mem::forget(work);
        std::fs::create_dir(folder.path().join(format!("{MARK}mine"))).unwrap();
        sweep(folder.path());
        let left: Vec<_> = std::fs::read_dir(folder.path()).unwrap().map(|one| one.unwrap().file_name().into_string().unwrap()).collect();
        assert_eq!(left, [format!("{MARK}mine")]);
        assert!(room(folder.path()) > 0);
        assert_eq!(room(Path::new("/nowhere/at/all")), 0);
    }
}
