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
    // A later word of the name begins so.
    if let Some(at) = name.match_indices(asked).map(|(i, _)| i).find(|i| name.as_bytes()[i - 1] == b' ') {
        return 820 - long - (name[..at].matches(' ').count() as i32).min(5) * 6;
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
            let one = name.split(' ').map(|w| if w == term { 740 } else if w.starts_with(term) { 700 } else if term.len() > 2 && w.contains(term) { 560 } else if kindly && slipped(w, term).is_some() { 420 } else { 0 }).max().unwrap_or(0);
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
    // Its letters are all there, in this order and close together: "ffox".
    if asked.len() >= 3 && name.starts_with(&asked[..asked.chars().next().map_or(0, char::len_utf8)]) {
        let (mut from, mut gaps) = (0, 0);
        for c in asked.chars() {
            match name[from..].find(c) {
                Some(at) => { gaps += at; from += at + c.len_utf8(); }
                None => return 0,
            }
        }
        if gaps <= asked.len() * 2 {
            return 380 - 12 * gaps as i32 - long / 2;
        }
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

/// The same said in the words of this computer, if that is something else.
pub fn said_otherwise(asked: &str) -> Option<String> {
    let mut text = format!(" {asked} ");
    let before = text.len();
    let mut changed = false;
    for (here, there) in SAME {
        let word = format!(" {here} ");
        if here != there && text.contains(&word) {
            text = text.replace(&word, &format!(" {there} "));
            changed = true;
        }
    }
    let _ = before;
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
    fn words_in_any_order() {
        assert!(fits("annual report 2026 pdf", "2026 report", false) > 600);
        assert_eq!(fits("annual report 2026 pdf", "2025 report", false), 0);
    }
    #[test]
    fn said_in_indonesian() {
        assert_eq!(said_otherwise("mulai ulang").as_deref(), Some("restart"));
        assert_eq!(said_otherwise("mode gelap").as_deref(), Some("dark mode"));
        assert_eq!(said_otherwise("firefox"), None);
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
