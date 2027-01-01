//! How well words fit a name. All of it works on plain text (`plain`): small letters without accents, one space between words.

/// Small letters, no accents, and a space for everything that parts words in the name of a file or an app.
pub fn plain(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for c in text.chars() {
        let c = match c {
            '.' | '_' | '-' | '/' | ',' | '(' | ')' | '[' | ']' | '\t' | '\n' | ' ' | '…' | ':' | '“' | '”' | '"' => ' ',
            'à'..='å' | 'À'..='Å' | 'ā' | 'ă' | 'ą' => 'a',
            'è'..='ë' | 'È'..='Ë' | 'ē' | 'ę' | 'ě' => 'e',
            'ì'..='ï' | 'Ì'..='Ï' | 'ī' | 'ı' => 'i',
            'ò'..='ö' | 'Ò'..='Ö' | 'ø' | 'Ø' | 'ō' | 'ő' => 'o',
            'ù'..='ü' | 'Ù'..='Ü' | 'ū' | 'ů' | 'ű' => 'u',
            'ç' | 'Ç' | 'ć' | 'č' => 'c',
            'ñ' | 'Ñ' | 'ń' | 'ň' => 'n',
            'ś' | 'š' | 'ş' | 'Š' | 'Ş' => 's',
            'ž' | 'ź' | 'ż' | 'Ž' => 'z',
            'ý' | 'ÿ' => 'y',
            'ł' | 'Ł' => 'l',
            'ğ' => 'g',
            _ => c,
        };
        if c == ' ' {
            if !out.is_empty() && !out.ends_with(' ') {
                out.push(' ');
            }
        } else if c.is_ascii() {
            out.push(c.to_ascii_lowercase());
        } else {
            out.extend(c.to_lowercase());
        }
    }
    out.truncate(out.trim_end().len());
    out
}

/// How many letters have to change, one put in the place of its neighbour counted once; more than `most` is None. Bytes are enough here.
fn apart(a: &[u8], b: &[u8], most: usize) -> Option<usize> {
    if a.len().abs_diff(b.len()) > most || a.len() > 40 || b.len() > 40 {
        return None;
    }
    let (mut two, mut one, mut now) = ([0usize; 41], [0usize; 41], [0usize; 41]);
    for (j, v) in one.iter_mut().enumerate().take(b.len() + 1) {
        *v = j;
    }
    for i in 1..=a.len() {
        now[0] = i;
        let mut best = i;
        for j in 1..=b.len() {
            let same = usize::from(a[i - 1] != b[j - 1]);
            let mut v = (one[j] + 1).min(now[j - 1] + 1).min(one[j - 1] + same);
            if i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] {
                v = v.min(two[j - 2] + 1);
            }
            now[j] = v;
            best = best.min(v);
        }
        if best > most {
            return None;
        }
        two = one;
        one = now;
    }
    (one[b.len()] <= most).then_some(one[b.len()])
}

const ROWS: [&[u8]; 3] = [b"qwertyuiop", b"asdfghjkl", b"zxcvbnm"];
/// Two keys that lie side by side, or one above the other.
fn beside(a: u8, b: u8) -> bool {
    let at = |c: u8| ROWS.iter().enumerate().find_map(|(r, row)| row.iter().position(|k| *k == c).map(|i| (r as i32, i as i32)));
    matches!((at(a), at(b)), (Some((r, i)), Some((s, j))) if (r, i) != (s, j) && (r - s).abs() <= 1 && (i - j).abs() <= 1)
}
/// Three or four letters, and one of them is the key next to the right one: "vkc" for "vlc". Longer words have `slipped`.
fn beside_it(word: &str, asked: &str) -> bool {
    let (w, a) = (word.as_bytes(), asked.as_bytes());
    if !(3..=4).contains(&a.len()) || w.len() < a.len() || w.len() > a.len() + 1 {
        return false;
    }
    let mut wrong = w.iter().zip(a).filter(|(x, y)| x != y);
    matches!((wrong.next(), wrong.next()), (Some((x, y)), None) if beside(*x, *y))
}

/// Where the words of a name are written together or apart another way: "word craft", "wifi", "visualstudio". `name` from a word on, without
/// looking at spaces. 0: no; 1: a later word; 2: from the first one on; 3: and it is all of it.
fn together(name: &str, asked: &str) -> u8 {
    let (n, a) = (name.as_bytes(), asked.as_bytes());
    let mut best = 0;
    for from in (0..n.len()).filter(|i| *i == 0 || n[i - 1] == b' ') {
        let mut rest = n[from..].iter().filter(|c| **c != b' ');
        if a.iter().filter(|c| **c != b' ').all(|c| rest.next() == Some(c)) {
            best = best.max(if from > 0 { 1 } else if rest.next().is_some() { 2 } else { 3 });
        }
    }
    best
}

/// All letters that were typed are there in this order, somewhere: "wlpr", "fmgr", "scrst". How good that is, 0 to 1: letters that begin a word
/// or follow each other are worth more, and every hole costs. Of all ways to lay the letters the best one counts (Smith and Waterman, as
/// fzf does it). The first letter has to begin a word.
fn scattered(name: &str, asked: &str) -> f32 {
    let (n, a) = (name.as_bytes(), asked.as_bytes());
    if a.len() < 3 || a.len() > 24 || a.len() > n.len() || !asked.is_ascii() {
        return 0.0;
    }
    let mut all = n.iter(); // nearly every name fails here already
    if !a.iter().all(|c| all.any(|x| x == c)) {
        return 0.0;
    }
    const NONE: i32 = -1000;
    let n = &n[..n.len().min(80)];
    let (mut last, mut now) = ([NONE; 80], [NONE; 80]); // the best way in which the letter before, and this one, lies just there
    for (i, c) in a.iter().enumerate() {
        let mut from = NONE; // the best of all that end two or more places before this one, less what the hole costs by now
        for j in 0..n.len() {
            if j >= 2 {
                from = (from - 1).max(last[j - 2] - 3);
            }
            let begins = j == 0 || n[j - 1] == b' ';
            now[j] = if n[j] != *c {
                NONE
            } else if i == 0 {
                if begins { 32 } else { NONE }
            } else {
                16 + (from + if begins { 8 } else { 0 }).max(if j > 0 { last[j - 1] + 4 } else { NONE })
            };
            if begins {
                from -= 10; // another word has begun: who means it types its first letter
            }
        }
        last = now;
    }
    let best = last.iter().max().copied().unwrap_or(NONE);
    (best as f32 / (32 + 20 * (a.len() as i32 - 1)) as f32).clamp(0.0, 1.0)
}

/// A word with a slip of the finger in it, or the beginning of one.
pub fn slipped(word: &str, asked: &str) -> Option<usize> {
    let (w, a) = (word.as_bytes(), asked.as_bytes());
    let most = match a.len() { 0..=3 => return None, 4..=6 => 1, _ => 2 };
    if w.first() != a.first() && a.len() < 5 {
        return None; // the first letter is rarely wrong, and short words are all alike
    }
    let begin = (a.len().saturating_sub(1)..=a.len() + 1).filter(|n| *n <= w.len()).filter_map(|n| apart(&w[..n], a, most)).min();
    apart(w, a, most).into_iter().chain(begin).min()
}

const ENOUGH: f32 = 0.7; // less than that is an accident: some letters of a long name are always somewhere

/// "vs" of "visual studio code", "sc" too: the first letters of words that follow each other.
fn initials(name: &str, asked: &str) -> bool {
    if !(2..=5).contains(&asked.len()) || !asked.is_ascii() {
        return false;
    }
    let firsts: Vec<u8> = name.split(' ').filter_map(|w| w.bytes().next()).collect();
    firsts.windows(asked.len()).any(|w| w == asked.as_bytes())
}

/// `name` and `asked` are plain. 1000: they are the same; 0: they have nothing to do with each other.
pub fn fits(name: &str, asked: &str, kindly: bool) -> i32 {
    if asked.is_empty() || name.is_empty() {
        return 0;
    }
    let long = (name.len() as i32 - asked.len() as i32).clamp(0, 60);
    if name == asked {
        return 1000;
    }
    if name.starts_with(asked) {
        return if name.as_bytes()[asked.len()] == b' ' { 940 - long / 2 } else { 900 - long };
    }
    let joined = if asked.len() >= 3 { together(name, asked) } else { 0 };
    if joined >= 2 {
        return if joined == 3 { 960 } else { 880 - long };
    }
    // A later word of the name begins so.
    if let Some(at) = name.match_indices(asked).map(|(i, _)| i).find(|i| name.as_bytes()[i - 1] == b' ') {
        return 820 - long - (name[..at].matches(' ').count() as i32).min(5) * 6;
    }
    if joined == 1 {
        return 800 - long;
    }
    // The first letters of its words: "vsc".
    if asked.len() >= 2 && !asked.contains(' ') {
        let mut firsts = name.split(' ').filter_map(|w| w.chars().next());
        if asked.chars().all(|c| firsts.any(|f| f == c)) && name.split(' ').next().is_some_and(|w| w.starts_with(&asked[..asked.chars().next().map_or(0, char::len_utf8)])) {
            return 760 - long;
        }
    }
    if asked.contains(' ') {
        // Every word that was asked for is somewhere in it, in any order.
        let mut all = 0;
        let mut count = 0;
        for term in asked.split(' ') {
            let one = name.split(' ').map(|w| if w == term { 740 } else if w.starts_with(term) { 700 } else if term.len() > 2 && w.contains(term) { 560 } else if kindly && (slipped(w, term).is_some() || beside_it(w, term)) { 420 } else if kindly && scattered(w, term) >= ENOUGH { 340 } else { 0 }).max().unwrap_or(0);
            let one = if one < 640 && initials(name, term) { 640 } else { one };
            if one == 0 {
                return 0;
            }
            all += one;
            count += 1;
        }
        return all / count - long / 2;
    }
    if asked.len() >= 2 && name.contains(asked) {
        return 620 - long;
    }
    if !kindly {
        return 0;
    }
    if let Some(slips) = name.split(' ').filter_map(|w| slipped(w, asked)).min() {
        return 480 - 70 * slips as i32 - long / 2;
    }
    if name.split(' ').any(|w| beside_it(w, asked)) {
        return 400 - long / 2;
    }
    let whole = scattered(name, asked);
    if whole >= ENOUGH {
        return 260 + ((whole - ENOUGH) / (1.0 - ENOUGH) * 200.0) as i32 - long / 2;
    }
    0
}

/// The words that somebody here says for the same thing. The longest first, so that "mulai ulang" is not "start".
const SAME: &[(&str, &str)] = &[
    ("tangkapan layar", "screenshot"), ("rekam layar", "record screen"), ("mulai ulang", "restart"), ("nyalakan ulang", "restart"), ("papan ketik", "keyboard"), ("kata sandi", "password"),
    ("jangan ganggu", "do not disturb"), ("mode gelap", "dark mode"), ("mode terang", "dark mode"), ("kunci layar", "lock screen"), ("latar belakang", "wallpaper"), ("toko aplikasi", "software"),
    ("pusat kontrol", "control centre"), ("kosongkan sampah", "empty trash"), ("paksa berhenti", "force quit"), ("warna aksen", "accent colour"), ("control center", "control centre"), ("dark theme", "dark mode"),
    ("turn off", "shut down"), ("power off", "shut down"), ("switch off", "shut down"), ("log off", "log out"), ("sign out", "log out"), ("reboot", "restart"), ("settings", "constants"), ("preferences", "constants"), ("system settings", "constants"),
    ("shutdown", "shut down"), ("logout", "log out"), ("matikan", "shut down"), ("tidur", "sleep"), ("kunci", "lock"), ("keluar", "log out"), ("gelap", "dark"), ("terang", "light"), ("pengaturan", "constants"), ("setelan", "constants"),
    ("layar", "display"), ("suara", "sound"), ("bunyi", "sound"), ("jaringan", "network"), ("baterai", "battery"), ("kalender", "calendar"), ("kalkulator", "calculator"), ("berkas", "files"), ("foto", "photo"), ("gambar", "pictures"),
    ("musik", "music"), ("lagu", "music"), ("sampah", "trash"), ("jam", "clock"), ("waktu", "time"), ("cuaca", "weather"), ("catatan", "notes"), ("peramban", "browser"), ("surat", "mail"), ("surel", "mail"), ("pembaruan", "update"),
    ("perbarui", "update"), ("tetikus", "mouse"), ("cetak", "print"), ("pencetak", "printer"), ("unduhan", "downloads"), ("dokumen", "documents"), ("desktop", "desktop"), ("aplikasi", "apps"), ("jendela", "window"), ("pemberitahuan", "notifications"),
    ("notifikasi", "notifications"), ("kecerahan", "brightness"), ("bahasa", "language"), ("huruf", "font"), ("warna", "colour"), ("color", "colour"), ("kamera", "camera"), ("peta", "maps"), ("terminal", "quantum"), ("finder", "vault"), ("calculator", "sigma"), ("senyum", "smile"),
    ("hati", "heart"), ("cinta", "love"), ("api", "fire"), ("tertawa", "joy"), ("menangis", "crying"), ("jempol", "thumbs up"), ("bintang", "star"), ("matahari", "sun"), ("bulan", "moon"), ("bunga", "flower"), ("kucing", "cat"), ("anjing", "dog"),
    ("rekam", "record"), ("alarm", "alarm"), ("pengingat", "reminder"), ("bagikan", "share"), ("kursor", "cursor"), ("sidik jari", "touch id"), ("pengguna", "users"), ("akun", "account"), ("penyimpanan", "storage"),
];

/// Words before a name that say what to do with it, which choosing it does anyway.
const OPENS: [&str; 14] = ["buka", "bukakan", "jalankan", "mulai", "tampilkan", "cari", "carikan", "lihat", "open", "launch", "start", "show", "find", "go to"];

/// The same said in the words of this computer, if that is something else. The last word may be begun only ("kalku"), and a word may have a
/// slip in it ("kalkulatro").
pub fn said_otherwise(asked: &str) -> Option<String> {
    let whole = SAME.iter().any(|(here, _)| here.contains(' ') && asked.starts_with(here)); // "mulai ulang" opens nothing
    let bare = OPENS.iter().find_map(|o| asked.strip_prefix(o)?.strip_prefix(' ')).filter(|rest| rest.len() > 1 && !whole);
    let mut text = format!(" {} ", bare.unwrap_or(asked));
    let mut changed = bare.is_some();
    let mut known = false;
    for (here, there) in SAME {
        let word = format!(" {here} ");
        if text.contains(&word) {
            known = true;
            if here != there {
                text = text.replace(&word, &format!(" {there} "));
                changed = true;
            }
        }
    }
    if !known {
        let typed = text.trim().to_string();
        let (before, last) = typed.rsplit_once(' ').map_or(("", typed.as_str()), |(b, l)| (b, l));
        let begun = |all: &str| SAME.iter().find(|(here, _)| all.len() >= 4 && here.len() > all.len() && here.starts_with(all));
        let meant = |all: &str| SAME.iter().filter(|(here, _)| all.len() >= 5 && here.len().abs_diff(all.len()) <= 1).filter_map(|s| slipped(s.0, all).map(|n| (n, s))).min_by_key(|(n, _)| *n).map(|(_, s)| s);
        if let Some((_, there)) = begun(&typed).or_else(|| meant(&typed)) {
            return Some((*there).to_string());
        }
        if let Some((_, there)) = begun(last).or_else(|| meant(last)) {
            return Some(format!("{before} {there}").trim().to_string());
        }
    }
    changed.then(|| text.trim().to_string())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn order(asked: &str, names: &[&str]) -> Vec<String> {
        let mut all: Vec<_> = names.iter().map(|n| (fits(&plain(n), asked, true), n.to_string())).filter(|(s, _)| *s > 0).collect();
        all.sort_by_key(|(s, _)| -s);
        all.into_iter().map(|(_, n)| n).collect()
    }

    #[test]
    fn plain_words() {
        assert_eq!(plain("  Ünïcode_File-Name.PDF "), "unicode file name pdf");
        assert_eq!(plain("Café…"), "cafe");
    }
    #[test]
    fn the_best_comes_first() {
        assert_eq!(order("fire", &["Campfire", "Firefox", "Web Firewall", "Fire"]), ["Fire", "Firefox", "Web Firewall", "Campfire"]);
        assert_eq!(order("vsc", &["Visual Studio Code", "Vesicle", "Discord"])[0], "Visual Studio Code");
    }
    #[test]
    fn slips_of_the_finger() {
        for (typed, meant) in [("firefix", "Firefox"), ("frefox", "Firefox"), ("ifrefox", "Firefox"), ("chromuim", "Chromium"), ("calender", "Calendar"), ("wallpeper", "Wallpaper")] {
            assert!(fits(&plain(meant), typed, true) > 300, "{typed}");
        }
        assert_eq!(fits("vault", "firefox", true), 0);
        assert_eq!(fits("notes", "vote", true), 0);
    }
    #[test]
    fn letters_that_are_scattered() {
        for (typed, meant) in [("wlpr", "Wallpaper"), ("fmgr", "File Manager"), ("scrst", "Screenshot"), ("ntwrk", "Network"), ("blth", "Bluetooth"), ("vlt", "Vault"), ("chrm", "Chromium"), ("stdio", "Visual Studio Code"), ("qntm", "Quantum"), ("ffx", "Firefox")] {
            let all = ["Visual Studio Code", "Disk Usage Analyzer", "Network Displays", "System Settings", "Force Quit Applications", "Record Screen with Sound", meant];
            assert!(fits(&plain(meant), typed, true) >= 250, "{typed}: {} {}", fits(&plain(meant), typed, true), scattered(&plain(meant), typed));
            assert_eq!(fits(&order(typed, &all)[0].to_lowercase(), typed, true), fits(&plain(meant), typed, true), "{typed}: {:?}", order(typed, &all));
        }
        for (typed, other) in [("set", "Disk Usage Tool"), ("note", "Network Displays Portal Helper"), ("mail", "Maximize All Windows"), ("vault", "Advanced User Settings"), ("cal", "Force Quit All")] {
            assert_eq!(fits(&plain(other), typed, true), 0, "{typed}");
        }
        assert_eq!(fits("wallpaper", "wlpr", false), 0); // only when nothing else is found
    }
    #[test]
    fn written_together_or_apart() {
        for (typed, meant) in [("wifi", "Wi-Fi"), ("word craft", "WordCraft"), ("visualstudio", "Visual Studio Code"), ("touchbar", "Touch Bar"), ("git hub", "GitHub Desktop"), ("studiocode", "Visual Studio Code")] {
            assert!(fits(&plain(meant), typed, false) > 750, "{typed}: {}", fits(&plain(meant), typed, false));
        }
        assert!(fits("firefox", "firefox", false) > fits("fire fox", "firefox", false));
    }
    #[test]
    fn the_key_next_to_it() {
        assert!(fits("vlc", "vkc", true) > 300);
        assert!(fits("mail", "maik", true) > 300);
        assert_eq!(fits("vlc", "vzc", true), 0);
    }
    #[test]
    fn some_words_short_and_some_long() {
        assert!(fits("visual studio code", "vs code", false) > 600);
        assert!(fits("libreoffice writer", "libre wrtr", true) > 300);
        assert_eq!(fits("visual studio code", "vs mail", true), 0);
    }
    #[test]
    fn words_in_any_order() {
        assert!(fits("annual report 2026 pdf", "2026 report", false) > 600);
        assert_eq!(fits("annual report 2026 pdf", "2025 report", false), 0);
    }
    #[test]
    fn said_in_indonesian() {
        assert_eq!(said_otherwise("mulai ulang").as_deref(), Some("restart"));
        assert_eq!(said_otherwise("mode gelap").as_deref(), Some("dark mode"));
        assert_eq!(said_otherwise("firefox"), None);
        assert_eq!(said_otherwise("kalku").as_deref(), Some("calculator"));
        assert_eq!(said_otherwise("kalkulatro").as_deref(), Some("calculator"));
        assert_eq!(said_otherwise("buka pengaturan").as_deref(), Some("constants"));
        assert_eq!(said_otherwise("open firefox").as_deref(), Some("firefox"));
        assert_eq!(said_otherwise("open"), None);
    }
    #[test]
    fn letters_of_all_kinds_do_no_harm() {
        for asked in ["é", "日本", "😀", "ß ß", "a😀", "日本語テスト"] {
            for name in ["日本語", "😀 grin", "éa", "abc 日本"] {
                let _ = (fits(&plain(name), &plain(asked), true), slipped(name, asked), said_otherwise(asked));
            }
        }
    }
}
