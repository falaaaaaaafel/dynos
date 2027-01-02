//! Sending files and folders to another device.

use crate::call::{Body, Line, Place, call};
use crate::cert::Identity;
use crate::wire::{Accepted, FileInfo, Info, MOST_FILES, Question, secret};
use bytes::Bytes;
use http_body_util::BodyExt;
use hyper::StatusCode;
use hyper::body::{Frame, SizeHint};
use std::collections::HashMap;
use std::fs::File;
use std::io::{self, Read};
use std::net::IpAddr;
use std::path::{Path, PathBuf};
use std::pin::Pin;
use std::sync::Arc;
use std::sync::atomic::{AtomicU64, Ordering::Relaxed};
use std::task::{Context, Poll};
use std::time::{Duration, Instant};
use tokio::sync::{mpsc, watch};

const BLOCK: usize = 256 << 10;
/// How long nothing may leave while something should. The connection itself gives up a little earlier (net::watched).
const SILENCE: Duration = Duration::from_secs(30);

#[derive(Debug, Clone, PartialEq)]
pub struct Item {
    pub path: PathBuf,
    pub name: String,
    pub size: u64,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Step {
    /// The other side is asked.
    Waits,
    Goes { sent: u64, size: u64 },
}

/// Why it did not work, in words for the person here
#[derive(Debug, Clone, PartialEq)]
pub enum Why {
    Declined,
    /// By the one who gets them
    Stopped,
    Other(String),
}

fn other<T>(words: impl Into<String>) -> Result<T, Why> {
    Err(Why::Other(words.into()))
}

/// All files that these paths stand for: of a folder everything in it, with its name in front. Links inside of folders are left out.
pub fn items(paths: &[PathBuf]) -> Result<Vec<Item>, Why> {
    let mut all = Vec::new();
    for path in paths {
        let name = path.file_name().map(|name| name.to_string_lossy().into_owned());
        let real = std::fs::canonicalize(path).or_else(|error| other(format!("{} cannot be read: {}.", name.clone().unwrap_or_default(), reason(&error))))?;
        let Some(name) = name.or_else(|| real.file_name().map(|name| name.to_string_lossy().into_owned())) else { return other("The whole disk cannot be sent.") };
        walk(&real, name, 0, &mut all)?;
    }
    if all.is_empty() { other("There is nothing in it to send.") } else { Ok(all) }
}

fn walk(path: &Path, name: String, deep: u32, all: &mut Vec<Item>) -> Result<(), Why> {
    let unreadable = |error: io::Error| Why::Other(format!("{name} cannot be read: {}.", reason(&error)));
    let about = std::fs::symlink_metadata(path).map_err(unreadable)?;
    if about.is_file() {
        // Said now, and not when half of it is on its way
        File::open(path).map_err(unreadable)?;
        if all.len() >= MOST_FILES {
            return other(format!("These are more than {MOST_FILES} files. Compress them first."));
        }
        all.push(Item { path: path.into(), name, size: about.len() });
    } else if about.is_dir() && deep < 30 {
        let mut inside: Vec<_> = std::fs::read_dir(path).and_then(Iterator::collect::<io::Result<_>>).map_err(unreadable)?;
        inside.sort_by_key(|one| one.file_name());
        for one in inside {
            walk(&one.path(), format!("{name}/{}", one.file_name().to_string_lossy()), deep + 1, all)?;
        }
    }
    Ok(())
}

fn reason(error: &io::Error) -> String {
    match error.kind() {
        io::ErrorKind::NotFound => "it is not there any more".into(),
        io::ErrorKind::PermissionDenied => "you may not open it".into(),
        _ => error.to_string(),
    }
}

/// Phones put pictures and films where they belong when they are told what something is.
fn kind(name: &str) -> &'static str {
    match name.rsplit_once('.').map_or("", |(_, end)| end).to_ascii_lowercase().as_str() {
        "jpg" | "jpeg" => "image/jpeg",
        "png" => "image/png",
        "gif" => "image/gif",
        "webp" => "image/webp",
        "heic" | "heif" => "image/heic",
        "avif" => "image/avif",
        "svg" => "image/svg+xml",
        "mp4" | "m4v" => "video/mp4",
        "mov" => "video/quicktime",
        "mkv" => "video/x-matroska",
        "webm" => "video/webm",
        "mp3" => "audio/mpeg",
        "m4a" => "audio/mp4",
        "flac" => "audio/flac",
        "wav" => "audio/wav",
        "ogg" | "opus" => "audio/ogg",
        "pdf" => "application/pdf",
        "txt" | "md" | "log" => "text/plain",
        "html" => "text/html",
        "csv" => "text/csv",
        "zip" => "application/zip",
        "apk" => "application/vnd.android.package-archive",
        "docx" => "application/vnd.openxmlformats-officedocument.wordprocessingml.document",
        "xlsx" => "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet",
        "pptx" => "application/vnd.openxmlformats-officedocument.presentationml.presentation",
        _ => "application/octet-stream",
    }
}

/// For the address of a request
fn escaped(text: &str) -> String {
    text.bytes().map(|b| if b.is_ascii_alphanumeric() || b"-_.~".contains(&b) { char::from(b).to_string() } else { format!("%{b:02X}") }).collect()
}

/// A file as the body of a request. It is read while it is sent, a block ahead.
struct Reading {
    blocks: mpsc::Receiver<io::Result<Bytes>>,
    left: u64,
    sent: Arc<AtomicU64>,
}

impl Reading {
    fn new(mut file: File, size: u64, sent: Arc<AtomicU64>) -> Reading {
        let (give, blocks) = mpsc::channel(2);
        tokio::task::spawn_blocking(move || {
            let mut left = size;
            while left > 0 {
                let mut block = vec![0u8; BLOCK.min(left as usize)];
                let read = match file.read(&mut block) {
                    Ok(0) => Err(io::Error::other("it has become shorter")),
                    other => other,
                };
                let end = read.is_err();
                let block = read.map(|length| {
                    block.truncate(length);
                    left -= length as u64;
                    Bytes::from(block)
                });
                if give.blocking_send(block).is_err() || end {
                    return;
                }
            }
        });
        Reading { blocks, left: size, sent }
    }
}

impl hyper::body::Body for Reading {
    type Data = Bytes;
    type Error = io::Error;
    fn poll_frame(mut self: Pin<&mut Self>, context: &mut Context<'_>) -> Poll<Option<io::Result<Frame<Bytes>>>> {
        if self.left == 0 {
            return Poll::Ready(None);
        }
        self.blocks.poll_recv(context).map(|block| match block {
            Some(Ok(block)) => {
                self.left -= block.len() as u64;
                self.sent.fetch_add(block.len() as u64, Relaxed);
                Some(Ok(Frame::data(block)))
            }
            Some(Err(error)) => Some(Err(error)),
            None => Some(Err(io::Error::other("the file ended"))),
        })
    }
    fn is_end_stream(&self) -> bool {
        self.left == 0
    }
    fn size_hint(&self) -> SizeHint {
        SizeHint::with_exact(self.left)
    }
}

/// Words that the other side sent along
fn message(answer: &[u8]) -> String {
    #[derive(serde::Deserialize)]
    struct Said {
        message: String,
    }
    serde_json::from_slice::<Said>(answer).map(|said| crate::wire::plain(&said.message, 160)).unwrap_or_default()
}

fn refused(who: &str, status: StatusCode, answer: &[u8]) -> Why {
    Why::Other(match status.as_u16() {
        401 => format!("{who} asks for a PIN. Turn it off in the settings of LocalSend there."),
        403 => return Why::Declined,
        409 => format!("{who} is busy with other files. Try again in a moment."),
        429 => format!("{who} was asked too often. Try again in a minute."),
        _ => match message(answer) {
            words if words.is_empty() => format!("{who} could not take the files (error {}).", status.as_u16()),
            words => format!("{who} could not take the files: {words}"),
        },
    })
}

/// Ends when the one who gets the files has stopped it.
async fn stopped(stops: &mut mpsc::UnboundedReceiver<(IpAddr, String)>, to: &Place, session: &str) {
    while let Some((ip, id)) = stops.recv().await {
        if ip == to.ip && id == session {
            return;
        }
    }
    std::future::pending().await
}

/// Ends when the person here stops it.
async fn halted(stop: &mut watch::Receiver<bool>) {
    if stop.wait_for(|stop| *stop).await.is_err() {
        std::future::pending().await
    }
}

/// Sends `items`. `stop` becomes true when the person here stops it; `stops` are all those who stop something that they get.
#[allow(clippy::too_many_arguments)]
pub async fn send(identity: &Identity, me: &Info, to: &Place, who: &str, items: &[Item], steps: impl Fn(Step), mut stop: watch::Receiver<bool>, mut stops: mpsc::UnboundedReceiver<(IpAddr, String)>) -> Result<(), Why> {
    steps(Step::Waits);
    let mut line = tokio::select! {
        line = call(identity, to, Duration::from_secs(6)) => line.or_else(|error| {
            eprintln!("{error}");
            other(format!("{who} does not answer. Open LocalSend there, keep its screen on, and stay on the same Wi-Fi."))
        })?,
        () = halted(&mut stop) => return Err(Why::Stopped),
    };
    let ids: Vec<String> = items.iter().map(|_| secret()).collect();
    let files = ids.iter().zip(items).map(|(id, item)| (id.clone(), FileInfo { id: id.clone(), file_name: item.name.clone(), size: item.size, file_type: kind(&item.name).into(), sha256: None })).collect();
    let question = Question { info: me.clone(), files };
    let asked = tokio::select! {
        asked = line.say("/api/localsend/v2/prepare-upload", &question, 16 << 20) => asked,
        // Somebody may look for the device first. Longer than this nobody waits for an answer.
        () = tokio::time::sleep(Duration::from_secs(180)) => { take_back(identity, to).await; return other(format!("Nobody answered on {who}.")) }
        () = halted(&mut stop) => { drop(line); take_back(identity, to).await; return Err(Why::Stopped) }
    };
    let (status, answer) = asked.or_else(|_| other(format!("The connection to {who} broke before there was an answer.")))?;
    if status == StatusCode::NO_CONTENT {
        return Ok(());
    }
    if !status.is_success() {
        return Err(refused(who, status, &answer));
    }
    let Ok(accepted) = serde_json::from_slice::<Accepted>(&answer) else { return other(format!("{who} gave an answer that cannot be read.")) };
    if accepted.files.is_empty() {
        return Err(Why::Declined);
    }
    let size = ids.iter().zip(items).filter(|(id, _)| accepted.files.contains_key(*id)).map(|(_, item)| item.size).sum();
    let result = tokio::select! {
        result = files_of(identity, to, who, line, items, &ids, &accepted, size, &steps) => match result {
            // It hangs up when somebody there stops it, and says so on another line: that may take a moment.
            Err(Why::Other(words)) => match tokio::time::timeout(Duration::from_secs(1), stopped(&mut stops, to, &accepted.session_id)).await {
                Ok(()) => Err(Why::Stopped),
                Err(_) => Err(Why::Other(words)),
            },
            result => return result,
        },
        () = stopped(&mut stops, to, &accepted.session_id) => return Err(Why::Stopped),
        () = halted(&mut stop) => Err(Why::Stopped),
    };
    // It does not have to wait for more.
    let _ = tokio::time::timeout(Duration::from_secs(3), async {
        if let Ok(mut line) = call(identity, to, Duration::from_secs(2)).await {
            let _ = line.say(&format!("/api/localsend/v2/cancel?sessionId={}", escaped(&accepted.session_id)), &HashMap::<String, String>::new(), 4096).await;
        }
    })
    .await;
    result
}

/// The question is taken back: for those who do not notice by themselves that nobody waits any more.
async fn take_back(identity: &Identity, to: &Place) {
    let _ = tokio::time::timeout(Duration::from_secs(2), async {
        if let Ok(mut line) = call(identity, to, Duration::from_secs(2)).await {
            let _ = line.say("/api/localsend/v2/cancel", &HashMap::<String, String>::new(), 4096).await;
        }
    })
    .await;
}

#[allow(clippy::too_many_arguments)]
async fn files_of(identity: &Identity, to: &Place, who: &str, mut line: Line, items: &[Item], ids: &[String], accepted: &Accepted, size: u64, steps: &impl Fn(Step)) -> Result<(), Why> {
    let broke = || Why::Other(format!("The connection to {who} broke. Not everything has arrived."));
    let mut before = 0;
    steps(Step::Goes { sent: 0, size });
    for (id, item) in ids.iter().zip(items) {
        let Some(token) = accepted.files.get(id) else { continue };
        let way = format!("/api/localsend/v2/upload?sessionId={}&fileId={}&token={}", escaped(&accepted.session_id), escaped(id), escaped(token));
        let mut tries = 0;
        loop {
            tries += 1;
            // Some hang up after each file.
            if !line.free().await {
                line = call(identity, to, Duration::from_secs(6)).await.map_err(|_| broke())?;
            }
            let file = File::open(&item.path).and_then(|file| file.metadata().map(|about| (file, about.len())));
            let (file, now) = file.map_err(|error| Why::Other(format!("{} cannot be read: {}.", item.name, reason(&error))))?;
            if now != item.size {
                return other(format!("{} has changed while it was being sent.", item.name));
            }
            let sent = Arc::new(AtomicU64::new(0));
            let body: Body = Reading::new(file, item.size, sent.clone()).boxed_unsync();
            let (status, answer) = {
                let mut answer = std::pin::pin!(line.post(&way, Some(item.size), body, 64 << 10));
                let mut moved = (0, Instant::now());
                let mut first = Some(Duration::from_millis(40));
                loop {
                    match tokio::time::timeout(first.take().unwrap_or(Duration::from_millis(250)), answer.as_mut()).await {
                        Ok(answer) => break answer.map_err(|error| {
                            eprintln!("{error}");
                            if std::fs::metadata(&item.path).is_ok_and(|about| about.len() == item.size) { broke() } else { Why::Other(format!("{} has changed while it was being sent.", item.name)) }
                        })?,
                        Err(_) => {
                            let now = sent.load(Relaxed);
                            if now != moved.0 {
                                moved = (now, Instant::now());
                                steps(Step::Goes { sent: before + now, size });
                            } else if moved.1.elapsed() > if now < item.size { SILENCE } else { SILENCE * 4 } {
                                return Err(broke());
                            }
                        }
                    }
                }
            };
            match status.as_u16() {
                200..=299 => break,
                // It did not arrive as it was sent: the same once more.
                422 if tries < 3 => continue,
                403 | 409 => return other(format!("{who} does not take the files any more.")),
                _ => return Err(refused(who, status, &answer)),
            }
        }
        before += item.size;
        steps(Step::Goes { sent: before, size });
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::testing::Folder;

    #[test]
    fn what_is_sent() {
        let folder = Folder::new();
        let at = folder.path();
        std::fs::create_dir_all(at.join("Holiday/day 1")).unwrap();
        std::fs::create_dir(at.join("empty")).unwrap();
        std::fs::write(at.join("Holiday/b.jpg"), "bb").unwrap();
        std::fs::write(at.join("Holiday/day 1/a.jpg"), "a").unwrap();
        std::os::unix::fs::symlink("/etc/passwd", at.join("Holiday/link")).unwrap();
        std::os::unix::fs::symlink(at.join("Holiday/b.jpg"), at.join("chosen.jpg")).unwrap();
        let named = |paths: &[&str]| items(&paths.iter().map(|path| at.join(path)).collect::<Vec<_>>()).map(|all| all.into_iter().map(|item| (item.name, item.size)).collect::<Vec<_>>());
        assert_eq!(named(&["Holiday", "chosen.jpg"]).unwrap(), [("Holiday/b.jpg".to_string(), 2), ("Holiday/day 1/a.jpg".to_string(), 1), ("chosen.jpg".to_string(), 2)]);
        assert_eq!(named(&["empty"]), other("There is nothing in it to send."));
        assert_eq!(named(&["gone.txt"]), other("gone.txt cannot be read: it is not there any more."));
        assert_eq!((kind("A.JPG"), kind("x"), kind("a.tar.zip")), ("image/jpeg", "application/octet-stream", "application/zip"));
        assert_eq!(escaped("a b&ü"), "a%20b%26%C3%BC");
    }
}
