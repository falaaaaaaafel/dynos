//! What goes over the network: LocalSend protocol 2, as https://github.com/localsend/protocol describes it.

use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::net::Ipv4Addr;

pub const PORT: u16 = 53317;
pub const GROUP: Ipv4Addr = Ipv4Addr::new(224, 0, 0, 167);
pub const VERSION: &str = "2.1";

/// The largest requests. A question names every file, and a folder can hold many thousands.
pub const SMALL: usize = 16 << 10;
pub const QUESTION: usize = 16 << 20;
pub const MOST_FILES: usize = 50_000;

/// A device: in an announcement, in `register`, and in the question before files come.
#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Info {
    #[serde(default)]
    pub alias: String,
    #[serde(default)]
    pub version: String,
    #[serde(default)]
    pub device_model: Option<String>,
    /// mobile, desktop, web, headless or server. A word that is not known counts as desktop.
    #[serde(default)]
    pub device_type: Option<String>,
    #[serde(default)]
    pub fingerprint: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub port: Option<u16>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub protocol: Option<String>,
    #[serde(default)]
    pub download: bool,
    /// Only over multicast: whether an answer is wanted. Some senders leave it out, and want one.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub announce: Option<bool>,
}

impl Info {
    pub fn kind(&self) -> &'static str {
        match self.device_type.as_deref().map(str::to_ascii_lowercase).as_deref() {
            Some("mobile") => "mobile",
            Some("web") => "web",
            Some("headless") => "headless",
            Some("server") => "server",
            _ => "desktop",
        }
    }
}

#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct FileInfo {
    pub id: String,
    pub file_name: String,
    pub size: u64,
    #[serde(default)]
    pub file_type: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub sha256: Option<String>,
}

#[derive(Debug, Serialize, Deserialize)]
pub struct Question {
    pub info: Info,
    pub files: HashMap<String, FileInfo>,
}

#[derive(Debug, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Accepted {
    pub session_id: String,
    /// The key of each file that is wanted
    pub files: HashMap<String, String>,
}

/// A name that somebody else chose, as one line of text: without signs that are not seen or turn the writing around.
pub fn plain(text: &str, most: usize) -> String {
    let kept: String = text.chars().filter(|c| !hidden(*c)).collect();
    kept.trim().chars().take(most).collect::<String>().trim_end().to_string()
}

pub fn hidden(c: char) -> bool {
    c.is_control() || matches!(c, '\u{200b}'..='\u{200f}' | '\u{2028}'..='\u{202e}' | '\u{2060}'..='\u{206f}' | '\u{feff}' | '\u{fff9}'..='\u{fffb}')
}

pub fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02X}")).collect()
}

/// A word that cannot be guessed.
pub fn secret() -> String {
    let mut bytes = [0u8; 16];
    ring::rand::SecureRandom::fill(&ring::rand::SystemRandom::new(), &mut bytes).expect("the kernel gives random numbers");
    hex(&bytes).to_lowercase()
}

/// "1.4 GB"
pub fn size(bytes: u64) -> String {
    for (unit, step) in [("GB", 1e9), ("MB", 1e6), ("KB", 1e3)] {
        let much = bytes as f64 / step;
        if much >= 1.0 {
            return if much < 10.0 { format!("{much:.1}").trim_end_matches(".0").to_string() + " " + unit } else { format!("{much:.0} {unit}") };
        }
    }
    format!("{bytes} bytes")
}

/// "photo.jpg", or "3 items". What is in a folder counts as one.
pub fn things<'a>(names: impl Iterator<Item = &'a str>) -> String {
    let mut tops: Vec<&str> = Vec::new();
    let mut seen = std::collections::HashSet::new();
    for top in names.map(|name| name.split('/').next().unwrap_or(name)) {
        if seen.insert(top) {
            tops.push(top);
        }
    }
    if tops.len() == 1 { plain(tops[0], 80) } else { format!("{} items", tops.len()) }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words() {
        assert_eq!(plain("  Ada\u{202e}'s\n phone\u{200b} ", 40), "Ada's phone");
        assert_eq!(plain(&"x".repeat(300), 40).len(), 40);
        assert_eq!((size(999), size(1_400_000_000), size(20_000_000), size(2_000)), ("999 bytes".into(), "1.4 GB".into(), "20 MB".into(), "2 KB".into()));
        assert_eq!(things(["a/1", "a/2"].into_iter()), "a");
        assert_eq!(things(["a/1", "b", "c"].into_iter()), "3 items");
        assert_eq!(secret().len(), 32);
        assert_ne!(secret(), secret());
    }

    #[test]
    fn what_others_send() {
        // The example of the specification, without `announce`, and one with a word that nobody knows yet
        let info: Info = serde_json::from_str(r#"{"alias":"Nice Orange","version":"2.0","deviceModel":"Samsung","deviceType":"mobile","fingerprint":"ab","port":53317,"protocol":"https","download":true}"#).unwrap();
        assert_eq!((info.kind(), info.announce, info.port), ("mobile", None, Some(53317)));
        let info: Info = serde_json::from_str(r#"{"alias":"x","deviceType":"toaster","deviceModel":null,"more":[1]}"#).unwrap();
        assert_eq!(info.kind(), "desktop");
        let asked: Question = serde_json::from_str(r#"{"info":{"alias":"x"},"files":{"1":{"id":"1","fileName":"a.png","size":3,"fileType":"image/png","sha256":null,"preview":"…","metadata":{"modified":"2021-01-01T12:34:56Z"}}}}"#).unwrap();
        assert_eq!(asked.files["1"].size, 3);
        assert!(serde_json::from_str::<Question>(r#"{"info":{"alias":"x"},"files":{"1":{"id":"1","fileName":"a","size":-3}}}"#).is_err());
    }
}
