//! Two of them on one computer: what arrives, what does not, and that nothing is left behind.

use crate::call::{Place, call, full, register};
use crate::cert::Identity;
use crate::send::{Item, Step, Why, items, send};
use crate::serve::{Answer, Event, How, Limits, Server, locked};
use crate::testing::Folder;
use crate::wire::{Info, VERSION};
use hyper::StatusCode;
use serde_json::{Value, json};
use std::collections::BTreeMap;
use std::net::{IpAddr, Ipv4Addr};
use std::os::unix::fs::MetadataExt;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use tokio::sync::{mpsc, oneshot, watch};

const SHORT: Limits = Limits { answer: Duration::from_secs(3), silence: Duration::from_secs(2), questions: (1000, 1000), room: true };

fn info(name: &str, identity: &Identity) -> Info {
    Info { alias: name.into(), version: VERSION.into(), fingerprint: identity.fingerprint.clone(), ..Info::default() }
}

/// One that receives, and a person who always says the same
struct There {
    server: Arc<Server>,
    place: Place,
    downloads: PathBuf,
    heard: Arc<Mutex<Vec<String>>>,
    ended: mpsc::UnboundedReceiver<(Vec<PathBuf>, usize, How)>,
    _folder: Folder,
}

/// `answer`: None: the person does nothing.
async fn there(limits: Limits, answer: Option<Answer>, ip: Ipv4Addr, downloads: Option<PathBuf>) -> There {
    let folder = Folder::new();
    let downloads = downloads.unwrap_or_else(|| folder.path().join("Downloads"));
    let identity = Arc::new(Identity::new());
    let (server, mut events) = Server::new(identity.clone(), || Info { alias: "Receiver".into(), version: VERSION.into(), ..Info::default() }, downloads.clone(), limits);
    let listener = tokio::net::TcpListener::bind((ip, 0)).await.unwrap();
    let place = Place { ip: ip.into(), port: listener.local_addr().unwrap().port(), fingerprint: Some(identity.fingerprint.clone()) };
    tokio::spawn(server.clone().run(listener));
    let heard: Arc<Mutex<Vec<String>>> = Arc::default();
    let (end, ended) = mpsc::unbounded_channel();
    let notes = heard.clone();
    tokio::spawn(async move {
        let mut open: Vec<oneshot::Sender<Answer>> = Vec::new();
        while let Some(event) = events.recv().await {
            let line = match event {
                Event::Ask { who, what, size, reply, .. } => {
                    match answer {
                        Some(answer) => drop(reply.send(answer)),
                        None => open.push(reply),
                    }
                    format!("ask {who}: {what}, {size}")
                }
                Event::Withdrawn { who, what, .. } => format!("withdrawn {who}: {what}"),
                Event::NoRoom { what, .. } => format!("no room for {what}"),
                Event::Coming { .. } => continue,
                Event::Ended { made, missing, how, .. } => {
                    let line = format!("ended {} {missing} {how:?}", made.len());
                    let _ = end.send((made, missing, how));
                    line
                }
            };
            locked(&notes).push(line);
        }
    });
    There { server, place, downloads, heard, ended, _folder: folder }
}

impl There {
    async fn end(&mut self) -> (Vec<PathBuf>, usize, How) {
        tokio::time::timeout(Duration::from_secs(60), self.ended.recv()).await.expect("it ends").unwrap()
    }
    fn heard(&self) -> Vec<String> {
        locked(&self.heard).clone()
    }
    /// Everything in Downloads, hidden things too
    fn all(&self) -> Vec<String> {
        let mut all: Vec<String> = std::fs::read_dir(&self.downloads).map(|all| all.map(|one| one.unwrap().file_name().into_string().unwrap()).collect()).unwrap_or_default();
        all.sort();
        all
    }
}

struct Sending {
    stop: watch::Sender<bool>,
    told: mpsc::UnboundedSender<(IpAddr, String)>,
    steps: Arc<Mutex<Vec<Step>>>,
    result: tokio::task::JoinHandle<Result<(), Why>>,
}

fn start(to: &Place, items: Vec<Item>) -> Sending {
    let (stop, halted) = watch::channel(false);
    let (told, stops) = mpsc::unbounded_channel();
    let steps: Arc<Mutex<Vec<Step>>> = Arc::default();
    let (to, notes) = (to.clone(), steps.clone());
    let result = tokio::spawn(async move {
        let me = Identity::new();
        send(&me, &info("Ada", &me), &to, "Receiver", &items, |step| locked(&notes).push(step), halted, stops).await
    });
    Sending { stop, told, steps, result }
}

async fn give(to: &Place, items: Vec<Item>) -> Result<(), Why> {
    let sending = start(to, items);
    let _hold = (sending.stop, sending.told);
    sending.result.await.unwrap()
}

fn file(at: &Path, name: &str, size: u64) -> Item {
    let path = at.join(name.replace('/', "_"));
    let bytes: Vec<u8> = (0..size).map(|n| (n * 31 % 251) as u8).collect();
    std::fs::write(&path, bytes).unwrap();
    Item { path, name: name.into(), size }
}

/// As large as it says, and hardly there
fn sparse(at: &Path, size: u64) -> Item {
    let path = at.join("large.bin");
    std::fs::File::create(&path).unwrap().set_len(size).unwrap();
    Item { path, name: "large.bin".into(), size }
}

async fn until(what: &str, mut is: impl FnMut() -> bool) {
    let start = Instant::now();
    while !is() {
        assert!(start.elapsed() < Duration::from_secs(20), "never: {what}");
        tokio::time::sleep(Duration::from_millis(20)).await;
    }
}

const HERE: Ipv4Addr = Ipv4Addr::LOCALHOST;

#[tokio::test(flavor = "multi_thread")]
async fn files_and_folders_arrive() {
    let mut there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let from = Folder::new();
    let all = vec![file(from.path(), "a.txt", 5), file(from.path(), "empty.txt", 0), file(from.path(), "Trip/1/b ü&.bin", 3_000_001), file(from.path(), "Trip/2/c.bin", 1 << 20)];
    std::fs::create_dir_all(&there.downloads).unwrap();
    std::fs::write(there.downloads.join("a.txt"), "mine").unwrap();
    let sending = start(&there.place, all.clone());
    assert_eq!(sending.result.await.unwrap(), Ok(()));
    // Everything is there when the sender hears that it has arrived.
    assert_eq!(there.all(), ["Trip", "a 2.txt", "a.txt", "empty.txt"]);
    assert_eq!(std::fs::read_to_string(there.downloads.join("a.txt")).unwrap(), "mine");
    for (item, at) in all.iter().zip(["a 2.txt", "empty.txt", "Trip/1/b ü&.bin", "Trip/2/c.bin"]) {
        assert!(std::fs::read(&item.path).unwrap() == std::fs::read(there.downloads.join(at)).unwrap(), "{at}");
    }
    let (made, missing, how) = there.end().await;
    assert_eq!((made.len(), missing, how), (3, 0, How::Through));
    assert_eq!(there.heard()[0], "ask Ada: 3 items, 4048582");
    let steps = locked(&sending.steps).clone();
    assert_eq!((steps[0], *steps.last().unwrap()), (Step::Waits, Step::Goes { sent: 4_048_582, size: 4_048_582 }));
    // And once more, at once
    assert_eq!(give(&there.place, all).await, Ok(()));
    assert_eq!(there.end().await.0.len(), 3);
}

#[tokio::test(flavor = "multi_thread")]
async fn two_hundred_small_ones() {
    let mut there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let from = Folder::new();
    let all: Vec<Item> = (0..200).map(|n| file(from.path(), &format!("photo {n}.jpg"), 900 + n)).collect();
    let start = Instant::now();
    assert_eq!(give(&there.place, all).await, Ok(()));
    println!("200 small files: {:?}", start.elapsed());
    assert_eq!((there.end().await.0.len(), there.all().len()), (200, 200));
}

#[tokio::test(flavor = "multi_thread")]
async fn a_large_one_is_never_in_memory() {
    let mut there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let from = Folder::new();
    let size = 1 << 30;
    let before = memory();
    let (done, peak) = (Arc::new(std::sync::atomic::AtomicBool::new(false)), Arc::new(std::sync::atomic::AtomicU64::new(0)));
    let watcher = { let (done, peak) = (done.clone(), peak.clone()); std::thread::spawn(move || while !done.load(std::sync::atomic::Ordering::Relaxed) { peak.fetch_max(memory(), std::sync::atomic::Ordering::Relaxed); std::thread::sleep(Duration::from_millis(5)) }) };
    let start = Instant::now();
    assert_eq!(give(&there.place, vec![sparse(from.path(), size)]).await, Ok(()));
    let took = start.elapsed();
    done.store(true, std::sync::atomic::Ordering::Relaxed);
    watcher.join().unwrap();
    let grown = peak.load(std::sync::atomic::Ordering::Relaxed).saturating_sub(before);
    println!("1 GiB to itself: {took:?}, {:.0} MB/s, {} MB more memory for both sides", size as f64 / 1e6 / took.as_secs_f64(), grown >> 20);
    assert!(grown < 120 << 20, "{grown}");
    assert_eq!(std::fs::metadata(there.end().await.0.remove(0)).unwrap().len(), size);
}

/// What this program has in memory, without what belongs to files
fn memory() -> u64 {
    let text = std::fs::read_to_string("/proc/self/status").unwrap();
    text.lines().find_map(|line| line.strip_prefix("RssAnon:")).and_then(|line| line.trim().trim_end_matches(" kB").parse::<u64>().ok()).unwrap() << 10
}

#[tokio::test(flavor = "multi_thread")]
async fn nothing_without_a_yes() {
    let from = Folder::new();
    for (answer, heard) in [(Answer::No, "ask"), (Answer::Locked, "ask")] {
        let there = there(SHORT, Some(answer), HERE, None).await;
        assert_eq!(give(&there.place, vec![file(from.path(), "a", 5)]).await, Err(Why::Declined));
        assert!(there.heard()[0].starts_with(heard));
        assert!(there.all().is_empty(), "{:?}", there.all());
    }
    // Nobody answers
    let there = there(SHORT, None, HERE, None).await;
    assert_eq!(give(&there.place, vec![file(from.path(), "a", 5)]).await, Err(Why::Declined));
    assert_eq!(there.heard(), ["ask Ada: a, 5", "withdrawn Ada: a"]);
    assert!(there.all().is_empty());
}

#[tokio::test(flavor = "multi_thread")]
async fn the_question_goes_with_the_one_who_asks() {
    let from = Folder::new();
    let there = there(Limits { answer: Duration::from_secs(60), ..SHORT }, None, HERE, None).await;
    // They stop it: the line is cut, and a word is said.
    let sending = start(&there.place, vec![file(from.path(), "a", 5)]);
    until("asked", || there.heard().len() == 1).await;
    sending.stop.send_replace(true);
    assert_eq!(sending.result.await.unwrap(), Err(Why::Stopped));
    until("withdrawn", || there.heard().len() == 2).await;
    // They only vanish.
    let sending = start(&there.place, vec![file(from.path(), "b", 5)]);
    until("asked", || there.heard().len() == 3).await;
    sending.result.abort();
    until("withdrawn", || there.heard().len() == 4).await;
    assert_eq!(there.heard(), ["ask Ada: a, 5", "withdrawn Ada: a", "ask Ada: b, 5", "withdrawn Ada: b"]);
    // Only the word is said, from the same address, on another line.
    let sending = start(&there.place, vec![file(from.path(), "c", 5)]);
    until("asked", || there.heard().len() == 5).await;
    let mut line = call(&Identity::new(), &there.place, Duration::from_secs(3)).await.unwrap();
    line.post("/api/localsend/v2/cancel", None, full(""), 1000).await.unwrap();
    assert_eq!(sending.result.await.unwrap(), Err(Why::Declined));
    assert_eq!(there.heard().last().unwrap(), "withdrawn Ada: c");
}

#[tokio::test(flavor = "multi_thread")]
async fn either_side_can_stop() {
    let from = Folder::new();
    let large = sparse(from.path(), 30 << 30);
    let mut there = there(Limits { room: false, ..SHORT }, Some(Answer::Yes), HERE, None).await;
    let under_way = |steps: &Arc<Mutex<Vec<Step>>>| locked(steps).iter().any(|step| matches!(step, Step::Goes { sent, .. } if *sent > 1 << 20));
    // The one who sends
    let sending = start(&there.place, vec![file(from.path(), "first", 5), large.clone()]);
    until("under way", || under_way(&sending.steps)).await;
    assert!(there.all()[0].starts_with(".dynos-localsend-"));
    sending.stop.send_replace(true);
    assert_eq!(sending.result.await.unwrap(), Err(Why::Stopped));
    assert_eq!(there.end().await, (vec![], 1, How::TheyStopped));
    assert!(there.all().is_empty(), "{:?}", there.all());
    // The one who gets it. The word that it says to the sender is the next test's.
    let sending = start(&there.place, vec![large]);
    until("under way", || under_way(&sending.steps)).await;
    there.server.stop(2);
    assert_eq!(there.end().await, (vec![], 1, How::WeStopped));
    assert!(matches!(sending.result.await.unwrap(), Err(Why::Other(_))));
    assert!(there.all().is_empty(), "{:?}", there.all());
    assert_eq!(give(&there.place, vec![file(from.path(), "after", 5)]).await, Ok(()));
}

#[tokio::test(flavor = "multi_thread")]
async fn two_at_once() {
    let from = Folder::new();
    let mut there = there(Limits { room: false, ..SHORT }, Some(Answer::Yes), HERE, None).await;
    let first = start(&there.place, vec![sparse(from.path(), 600 << 20)]);
    until("under way", || !there.heard().is_empty()).await;
    let Err(Why::Other(words)) = give(&there.place, vec![file(from.path(), "b", 5)]).await else { panic!("the second one came in") };
    assert_eq!(words, "Receiver is busy with other files. Try again in a moment.");
    // It did not hurt the first one.
    assert_eq!(first.result.await.unwrap(), Ok(()));
    assert_eq!(there.end().await.1, 0);
    assert_eq!(give(&there.place, vec![file(from.path(), "b", 5)]).await, Ok(()));
    assert_eq!(there.heard().iter().filter(|line| line.starts_with("ask")).count(), 2);
}

/// Asks with words of its own, as somebody would who means harm or has a mistake.
async fn raw(there: &There, way: &str, body: impl Into<bytes::Bytes>) -> (StatusCode, Value) {
    let mut line = call(&Identity::new(), &Place { fingerprint: None, ..there.place.clone() }, Duration::from_secs(3)).await.unwrap();
    let (status, answer) = line.post(way, None, full(body.into()), 1 << 20).await.unwrap();
    (status, serde_json::from_slice(&answer).unwrap_or_default())
}

fn question(files: &[(&str, &str, u64, Option<&str>)]) -> String {
    let files: BTreeMap<_, _> = files.iter().map(|(id, name, size, sum)| (*id, json!({ "id": id, "fileName": name, "size": size, "fileType": "image/png", "sha256": sum }))).collect();
    json!({ "info": { "alias": "Eve", "version": "2.0", "deviceType": "mobile", "fingerprint": "x", "port": 1, "protocol": "https", "download": false }, "files": files }).to_string()
}

const ASK: &str = "/api/localsend/v2/prepare-upload";

/// `raw` shows a certificate, so its words about who it is must fit; this one is an older version without any.
async fn old(there: &There, way: &str, length: Option<u64>, body: impl Into<bytes::Bytes>) -> (StatusCode, Value) {
    use tokio::io::{AsyncReadExt, AsyncWriteExt};
    #[derive(Debug)]
    struct Any;
    impl rustls::client::danger::ServerCertVerifier for Any {
        fn verify_server_cert(&self, _: &rustls::pki_types::CertificateDer<'_>, _: &[rustls::pki_types::CertificateDer<'_>], _: &rustls::pki_types::ServerName<'_>, _: &[u8], _: rustls::pki_types::UnixTime) -> Result<rustls::client::danger::ServerCertVerified, rustls::Error> {
            Ok(rustls::client::danger::ServerCertVerified::assertion())
        }
        fn verify_tls12_signature(&self, _: &[u8], _: &rustls::pki_types::CertificateDer<'_>, _: &rustls::DigitallySignedStruct) -> Result<rustls::client::danger::HandshakeSignatureValid, rustls::Error> {
            Ok(rustls::client::danger::HandshakeSignatureValid::assertion())
        }
        fn verify_tls13_signature(&self, _: &[u8], _: &rustls::pki_types::CertificateDer<'_>, _: &rustls::DigitallySignedStruct) -> Result<rustls::client::danger::HandshakeSignatureValid, rustls::Error> {
            Ok(rustls::client::danger::HandshakeSignatureValid::assertion())
        }
        fn supported_verify_schemes(&self) -> Vec<rustls::SignatureScheme> {
            crate::cert::provider().signature_verification_algorithms.supported_schemes()
        }
    }
    let config = rustls::ClientConfig::builder_with_provider(Arc::new(crate::cert::provider())).with_safe_default_protocol_versions().unwrap().dangerous().with_custom_certificate_verifier(Arc::new(Any)).with_no_client_auth();
    let stream = tokio::net::TcpStream::connect((there.place.ip, there.place.port)).await.unwrap();
    let mut stream = tokio_rustls::TlsConnector::from(Arc::new(config)).connect("localhost".try_into().unwrap(), stream).await.unwrap();
    let body: bytes::Bytes = body.into();
    stream.write_all(format!("POST {way} HTTP/1.1\r\nhost: x\r\nconnection: close\r\ncontent-length: {}\r\n\r\n", length.unwrap_or(body.len() as u64)).as_bytes()).await.unwrap();
    let _ = stream.write_all(&body).await;
    let mut answer = Vec::new();
    let _ = stream.read_to_end(&mut answer).await;
    let text = String::from_utf8_lossy(&answer);
    let status = text.split(' ').nth(1).and_then(|code| code.parse().ok()).unwrap_or(StatusCode::IM_A_TEAPOT);
    (status, text.split_once("\r\n\r\n").and_then(|(_, body)| serde_json::from_str(body).ok()).unwrap_or_default())
}

#[tokio::test(flavor = "multi_thread")]
async fn harmful_questions() {
    let there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let many: String = question(&[]).replace("\"files\":{}", &format!("\"files\":{{{}}}", (0..50_001).map(|n| format!("\"{n}\":{{\"id\":\"{n}\",\"fileName\":\"{n}\",\"size\":1}}")).collect::<Vec<_>>().join(",")));
    for (words, want) in [
        ("".to_string(), 400),
        ("{".into(), 400),
        ("[".repeat(100_000), 400),
        (question(&[]), 400),
        (question(&[("1", "../../.bashrc", 5, None)]), 400),
        (question(&[("1", "fine", 5, None), ("2", "/etc/passwd", 5, None)]), 400),
        (question(&[("1", "a", u64::MAX, None), ("2", "b", 5, None)]), 400),
        (question(&[("1", "a", u64::MAX, None)]), 500),
        (many, 400),
        (format!("{{\"x\":\"{}\"}}", "x".repeat(17 << 20)), 413),
    ] {
        let start: String = words.chars().take(60).collect();
        assert_eq!(old(&there, ASK, None, words).await.0.as_u16(), want, "{start}");
    }
    assert_eq!(there.heard(), ["no room for a"]);
    // One that shows a certificate and says that it is somebody else
    assert_eq!(raw(&there, ASK, question(&[("1", "a", 5, None)])).await.0, 403);
    assert_eq!(raw(&there, "/api/localsend/v2/register", json!({ "alias": "Eve", "fingerprint": "AB".repeat(32) }).to_string()).await.0, 403);
    assert_eq!(raw(&there, "/../../etc/passwd", "").await.0, 404);
    assert!(there.all().is_empty() && there.server.peers.list().is_empty());
}

#[tokio::test(flavor = "multi_thread")]
async fn harmful_files() {
    let mut there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let good = crate::wire::hex(ring::digest::digest(&ring::digest::SHA256, b"12345").as_ref());
    let (status, answer) = old(&there, ASK, None, question(&[("1", "sum.txt", 5, Some(&good)), ("2", "long", 5, None), ("3", "short", 5, None), ("4", ".hidden", 5, None), ("5", "gone", 5, None)])).await;
    assert_eq!(status, 200);
    let way = |file: &str, token: &str| format!("/api/localsend/v2/upload?sessionId={}&fileId={file}&token={token}", answer["sessionId"].as_str().unwrap());
    let token = |file: &str| answer["files"][file].as_str().unwrap().to_string();
    assert_eq!(old(&there, &way("1", "wrong"), None, "12345").await.0, 403);
    assert_eq!(old(&there, &way("9", &token("1")), None, "12345").await.0, 403);
    assert_eq!(old(&there, &way("1", &token("2")), None, "12345").await.0, 403);
    assert_eq!(old(&there, "/api/localsend/v2/upload?sessionId=x&fileId=1&token=x", None, "12345").await.0, 403);
    assert_eq!(old(&there, "/api/localsend/v2/upload", None, "12345").await.0, 400);
    // What arrives damaged may come again, and what has come may not.
    assert_eq!(old(&there, &way("1", &token("1")), None, "12346").await.0, 422);
    assert_eq!(old(&there, &way("1", &token("1")), None, "12345").await.0, 200);
    assert_eq!(old(&there, &way("1", &token("1")), None, "12345").await.0, 409);
    assert_eq!(old(&there, &way("2", &token("2")), None, "1234567").await.0, 400);
    assert_eq!(old(&there, &way("3", &token("3")), None, "123").await.0, 400);
    assert_eq!(old(&there, &way("4", &token("4")), None, "12345").await.0, 200);
    // The last one is never sent: what is whole stays.
    let (made, missing, how) = there.end().await;
    assert_eq!((made.len(), missing, how), (2, 3, How::Lost));
    assert_eq!(there.all(), ["hidden", "sum.txt"]);
    assert_eq!(std::fs::metadata(there.downloads.join("hidden")).unwrap().mode() & 0o111, 0);
}

#[tokio::test(flavor = "multi_thread")]
async fn not_too_many_questions() {
    let there = there(Limits { questions: (3, 8), ..SHORT }, Some(Answer::No), HERE, None).await;
    let codes: Vec<u16> = { let mut codes = Vec::new(); for _ in 0..5 { codes.push(old(&there, ASK, None, question(&[("1", "a", 5, None)])).await.0.as_u16()) } codes };
    assert_eq!(codes, [403, 403, 403, 429, 429]);
    assert_eq!(there.heard().len(), 3);
}

#[tokio::test(flavor = "multi_thread")]
async fn who_it_is_must_be_true() {
    let there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let from = Folder::new();
    let wrong = Place { fingerprint: Some("AB".repeat(32)), ..there.place.clone() };
    assert!(matches!(give(&wrong, vec![file(from.path(), "a", 5)]).await, Err(Why::Other(words)) if words.starts_with("Receiver does not answer.")));
    assert!(there.heard().is_empty());
}

#[tokio::test(flavor = "multi_thread")]
async fn saying_hello() {
    let there = there(SHORT, None, HERE, None).await;
    let me = Identity::new();
    let heard = register(&me, &Place { fingerprint: None, ..there.place.clone() }, &Info { port: Some(4000), ..info("Ada's phone", &me) }, Duration::from_secs(3)).await.unwrap();
    assert_eq!((heard.alias.as_str(), Some(&heard.fingerprint)), ("Receiver", there.place.fingerprint.as_ref()));
    let list = there.server.peers.list();
    assert_eq!((list[0].name.as_str(), list[0].id.clone()), ("Ada's phone", format!("127.0.0.1:4000/{}", me.fingerprint)));
}

#[tokio::test(flavor = "multi_thread")]
async fn files_that_change_meanwhile() {
    let there = there(SHORT, Some(Answer::Yes), HERE, None).await;
    let from = Folder::new();
    let item = file(from.path(), "a", 5);
    std::fs::write(&item.path, "1234567").unwrap();
    assert_eq!(give(&there.place, vec![item]).await, Err(Why::Other("a has changed while it was being sent.".into())));
    until("nothing is left", || there.all().is_empty()).await;
    assert_eq!(items(&[from.path().join("nothing")]), Err(Why::Other("nothing cannot be read: it is not there any more.".into())));
}
