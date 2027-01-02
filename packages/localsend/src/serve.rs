//! What others may ask of this computer: who it is, and whether it takes their files. One question at a time, one sharing at a time,
//! and nothing comes in before the person here has said yes to it.

use crate::call::{Place, call};
use crate::cert::{Identity, fingerprint};
use crate::find::Peers;
use crate::net::{local, watched};
use crate::save::{Work, names, room};
use crate::wire::{Accepted, FileInfo, Info, MOST_FILES, PORT, QUESTION, Question, SMALL, plain, secret, things};
use bytes::Bytes;
use http_body_util::{BodyExt, Full, Limited};
use hyper::body::Incoming;
use hyper::{Method, Request, Response, StatusCode};
use hyper_util::rt::{TokioIo, TokioTimer};
use std::collections::{HashMap, VecDeque};
use std::io::{self, Write};
use std::net::IpAddr;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicU64, AtomicUsize, Ordering::Relaxed};
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::{Duration, Instant};
use tokio::net::TcpListener;
use tokio::sync::{Notify, Semaphore, broadcast, mpsc, oneshot, watch};
use tokio::time::timeout;

const BLOCK: usize = 1 << 20;

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Answer {
    Yes,
    No,
    /// Nobody is asked: the screen is locked.
    Locked,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum How {
    /// Everything that was announced has been sent, or has failed on its own.
    Through,
    /// Nothing came any more.
    Lost,
    TheyStopped,
    WeStopped,
    DiskFull,
}

/// For the person at the screen. `key` is the same for everything that belongs to one sharing.
#[derive(Debug)]
pub enum Event {
    Ask { key: u64, who: String, what: String, size: u64, reply: oneshot::Sender<Answer> },
    /// The question is over without an answer.
    Withdrawn { key: u64, who: String, what: String },
    NoRoom { who: String, what: String, size: u64 },
    Coming { key: u64, who: String, what: String, got: u64, size: u64 },
    /// `made` is in Downloads now; `missing` files did not come whole.
    Ended { key: u64, who: String, what: String, made: Vec<PathBuf>, missing: usize, how: How },
}

#[derive(Clone, Copy)]
pub struct Limits {
    /// How long a question stands.
    pub answer: Duration,
    /// How long nothing may come while something should.
    pub silence: Duration,
    /// Questions in a minute: from one address, and from all
    pub questions: (usize, usize),
    /// Whether the room on the disk is looked at before the question
    pub room: bool,
}

impl Default for Limits {
    fn default() -> Self {
        Limits { answer: Duration::from_secs(60), silence: Duration::from_secs(25), questions: (4, 8), room: true }
    }
}

enum Slot {
    Free,
    Asking { ip: IpAddr, over: Arc<Notify> },
    Busy(Arc<Session>),
}

#[derive(PartialEq)]
enum State {
    Waits,
    Comes,
    Whole,
    Failed,
}

struct Expected {
    number: usize,
    token: String,
    name: String,
    size: u64,
    sha256: Option<String>,
    state: State,
    tries: u8,
}

struct Session {
    key: u64,
    id: String,
    ip: IpAddr,
    /// Where the sender hears that it was stopped here
    back: Place,
    who: String,
    what: String,
    size: u64,
    got: AtomicU64,
    files: Mutex<HashMap<String, Expected>>,
    /// How many of them are neither whole nor lost yet
    open: AtomicUsize,
    work: Mutex<Option<Work>>,
    /// Uploads that are under way, and when something came last
    busy: AtomicUsize,
    last: Mutex<Instant>,
    ended: AtomicBool,
    stop: watch::Sender<Option<How>>,
}

pub struct Server {
    pub identity: Arc<Identity>,
    me: Box<dyn Fn() -> Info + Send + Sync>,
    downloads: PathBuf,
    limits: Limits,
    events: mpsc::UnboundedSender<Event>,
    slot: Mutex<Slot>,
    asked: Mutex<VecDeque<(Instant, IpAddr)>>,
    keys: AtomicU64,
    reading: Semaphore,
    pub peers: Peers,
    /// Somebody who gets files from here has stopped it: address and session.
    pub stops: broadcast::Sender<(IpAddr, String)>,
}

type Reply = Response<Full<Bytes>>;

fn reply(status: StatusCode, body: &impl serde::Serialize) -> Reply {
    let mut response = Response::new(Full::new(serde_json::to_vec(body).unwrap_or_default().into()));
    *response.status_mut() = status;
    response.headers_mut().insert("content-type", hyper::header::HeaderValue::from_static("application/json"));
    response
}

fn refuse(status: StatusCode, why: &str) -> Reply {
    reply(status, &serde_json::json!({ "message": why }))
}

pub fn locked<T>(what: &Mutex<T>) -> MutexGuard<'_, T> {
    what.lock().unwrap_or_else(|broken| broken.into_inner())
}

/// Of ?a=b&c=d, with the signs that % stands for
fn query(request: &Request<Incoming>, name: &str) -> Option<String> {
    let value = request.uri().query()?.split('&').find_map(|pair| pair.strip_prefix(name)?.strip_prefix('='))?;
    let mut bytes = value.bytes();
    let mut text = Vec::new();
    while let Some(byte) = bytes.next() {
        text.push(match byte {
            b'%' => (char::from(bytes.next()?).to_digit(16)? * 16 + char::from(bytes.next()?).to_digit(16)?) as u8,
            b'+' => b' ',
            other => other,
        });
    }
    String::from_utf8(text).ok()
}

impl Server {
    pub fn new(identity: Arc<Identity>, me: impl Fn() -> Info + Send + Sync + 'static, downloads: PathBuf, limits: Limits) -> (Arc<Server>, mpsc::UnboundedReceiver<Event>) {
        let (events, heard) = mpsc::unbounded_channel();
        let server = Server {
            identity,
            me: Box::new(me),
            downloads,
            limits,
            events,
            slot: Mutex::new(Slot::Free),
            asked: Mutex::default(),
            keys: AtomicU64::new(1),
            reading: Semaphore::new(2),
            peers: Peers::default(),
            stops: broadcast::channel(16).0,
        };
        (Arc::new(server), heard)
    }

    pub fn me(&self) -> Info {
        Info { fingerprint: self.identity.fingerprint.clone(), ..(self.me)() }
    }

    /// The person here stops what comes in.
    pub fn stop(&self, key: u64) {
        if let Slot::Busy(session) = &*locked(&self.slot)
            && session.key == key
        {
            session.stop.send_replace(Some(How::WeStopped));
        }
    }

    pub async fn run(self: Arc<Self>, listener: TcpListener) {
        let secure = tokio_rustls::TlsAcceptor::from(self.identity.server());
        let all = Arc::new(Semaphore::new(48));
        let each: Arc<Mutex<HashMap<IpAddr, usize>>> = Arc::default();
        loop {
            let Ok((stream, from)) = listener.accept().await else {
                tokio::time::sleep(Duration::from_millis(300)).await;
                continue;
            };
            let ip = from.ip().to_canonical();
            let Some(place) = all.clone().try_acquire_owned().ok().filter(|_| local(ip) && watched(&stream).is_ok()) else { continue };
            {
                let mut each = locked(&each);
                let count = each.entry(ip).or_default();
                if *count >= 16 {
                    continue;
                }
                *count += 1;
            }
            let (server, secure, each) = (self.clone(), secure.clone(), each.clone());
            tokio::spawn(async move {
                if let Ok(Ok(stream)) = timeout(Duration::from_secs(10), secure.accept(stream)).await {
                    let shown = stream.get_ref().1.peer_certificates().and_then(|all| all.first()).map(|cert| fingerprint(cert));
                    let answer = hyper::service::service_fn(move |request| {
                        let (server, shown) = (server.clone(), shown.clone());
                        async move { Ok::<_, std::convert::Infallible>(server.answer(request, ip, shown).await) }
                    });
                    let _ = hyper::server::conn::http1::Builder::new().timer(TokioTimer::new()).header_read_timeout(Duration::from_secs(30)).max_buf_size(64 << 10).serve_connection(TokioIo::new(stream), answer).await;
                }
                let mut each = locked(&each);
                if let Some(count) = each.get_mut(&ip) {
                    *count -= 1;
                    if *count == 0 {
                        each.remove(&ip);
                    }
                }
                drop(place);
            });
        }
    }

    async fn answer(self: Arc<Self>, request: Request<Incoming>, ip: IpAddr, shown: Option<String>) -> Reply {
        let way = request.uri().path().to_string();
        match (request.method(), way.strip_prefix("/api/localsend/v2/").unwrap_or("")) {
            (&Method::GET, "info") => reply(StatusCode::OK, &self.me()),
            (&Method::POST, "register") => self.register(request, ip, shown).await,
            (&Method::POST, "prepare-upload") => self.question(request, ip, shown).await,
            (&Method::POST, "upload") => self.upload(request, ip).await,
            (&Method::POST, "cancel") => self.cancel(&request, ip),
            _ => refuse(StatusCode::NOT_FOUND, "There is no such thing here."),
        }
    }

    async fn read<T: serde::de::DeserializeOwned>(request: Request<Incoming>, most: usize) -> Result<T, Reply> {
        let body = match timeout(Duration::from_secs(15), Limited::new(request.into_body(), most).collect()).await {
            Ok(Ok(body)) => body.to_bytes(),
            Ok(Err(error)) if error.is::<http_body_util::LengthLimitError>() => return Err(refuse(StatusCode::PAYLOAD_TOO_LARGE, "This is too much at once.")),
            _ => return Err(refuse(StatusCode::REQUEST_TIMEOUT, "The request did not come.")),
        };
        serde_json::from_slice(&body).map_err(|_| refuse(StatusCode::BAD_REQUEST, "This cannot be read."))
    }

    async fn register(&self, request: Request<Incoming>, ip: IpAddr, shown: Option<String>) -> Reply {
        let info: Info = match Self::read(request, SMALL).await {
            Ok(info) => info,
            Err(reply) => return reply,
        };
        if shown.is_some_and(|shown| !shown.eq_ignore_ascii_case(&info.fingerprint)) {
            return refuse(StatusCode::FORBIDDEN, "This is not your fingerprint.");
        }
        self.peers.add(&info, ip, &self.identity.fingerprint);
        reply(StatusCode::OK, &Info { port: None, protocol: None, ..self.me() })
    }

    /// Whether this one may ask once more now.
    fn may_ask(&self, ip: IpAddr) -> bool {
        let mut asked = locked(&self.asked);
        asked.retain(|(when, _)| when.elapsed() < Duration::from_secs(60));
        let (one, all) = self.limits.questions;
        let may = asked.len() < all && asked.iter().filter(|(_, other)| *other == ip).count() < one;
        if may {
            asked.push_back((Instant::now(), ip));
        }
        may
    }

    async fn question(self: Arc<Self>, request: Request<Incoming>, ip: IpAddr, shown: Option<String>) -> Reply {
        let busy = || refuse(StatusCode::CONFLICT, "This computer is busy with other files.");
        if !matches!(*locked(&self.slot), Slot::Free) {
            return busy();
        }
        let Question { info, files } = {
            let Ok(_turn) = self.reading.try_acquire() else { return busy() };
            match Self::read(request, QUESTION).await {
                Ok(question) => question,
                Err(reply) => return reply,
            }
        };
        if shown.is_some_and(|shown| !shown.eq_ignore_ascii_case(&info.fingerprint)) {
            return refuse(StatusCode::FORBIDDEN, "This is not your fingerprint.");
        }
        if files.is_empty() || files.len() > MOST_FILES {
            return refuse(StatusCode::BAD_REQUEST, if files.is_empty() { "There are no files." } else { "These are too many files at once." });
        }
        // In the order of their names, so that two of one name are numbered as somebody would expect.
        let mut listed: Vec<(String, FileInfo)> = files.into_iter().collect();
        listed.sort_by(|a, b| (&a.1.file_name, &a.0).cmp(&(&b.1.file_name, &b.0)));
        let Some(names) = names(listed.iter().map(|(_, file)| file)) else { return refuse(StatusCode::BAD_REQUEST, "A file has a name that is not allowed.") };
        let Some(size) = listed.iter().try_fold(0u64, |sum, (_, file)| sum.checked_add(file.size)) else { return refuse(StatusCode::BAD_REQUEST, "These sizes cannot be.") };
        if !self.may_ask(ip) {
            return refuse(StatusCode::TOO_MANY_REQUESTS, "These are too many questions. Try again in a minute.");
        }
        let who = Some(plain(&info.alias, 40)).filter(|name| !name.is_empty()).unwrap_or_else(|| "A device".into());
        let what = things(names.iter().map(String::as_str));

        // From here on it is the turn of this one, until that is dropped: also when they go away while the question stands.
        let over = Arc::new(Notify::new());
        {
            let mut slot = locked(&self.slot);
            if !matches!(*slot, Slot::Free) {
                return busy();
            }
            *slot = Slot::Asking { ip, over: over.clone() };
        }
        let key = self.keys.fetch_add(1, Relaxed);
        let mut turn = Turn { server: self.clone(), open: None };
        let _ = std::fs::create_dir_all(&self.downloads);
        if self.limits.room && size > room(&self.downloads) {
            let _ = self.events.send(Event::NoRoom { who, what, size });
            return refuse(StatusCode::INTERNAL_SERVER_ERROR, "There is not enough room on the disk of this computer.");
        }
        let (tell, told) = oneshot::channel();
        turn.open = Some((key, who.clone(), what.clone()));
        if self.events.send(Event::Ask { key, who: who.clone(), what: what.clone(), size, reply: tell }).is_err() {
            return refuse(StatusCode::INTERNAL_SERVER_ERROR, "Nobody can be asked.");
        }
        let answer = tokio::select! {
            answer = told => answer.unwrap_or(Answer::No),
            () = over.notified() => return refuse(StatusCode::FORBIDDEN, "You have stopped it."),
            () = tokio::time::sleep(self.limits.answer) => return refuse(StatusCode::FORBIDDEN, "Nobody has answered."),
        };
        turn.open = None;
        match answer {
            Answer::Yes => {}
            Answer::No => return refuse(StatusCode::FORBIDDEN, "The files were declined."),
            Answer::Locked => return refuse(StatusCode::FORBIDDEN, "The screen of this computer is locked."),
        }
        let work = match Work::new(&self.downloads) {
            Ok(work) => work,
            Err(error) => {
                eprintln!("Downloads cannot be used: {error}");
                let _ = self.events.send(Event::NoRoom { who, what, size });
                return refuse(StatusCode::INTERNAL_SERVER_ERROR, "This computer cannot save the files.");
            }
        };
        let mut tokens = HashMap::new();
        let mut expected = HashMap::new();
        for (number, ((id, file), name)) in listed.into_iter().zip(names).enumerate() {
            let token = secret();
            tokens.insert(id.clone(), token.clone());
            expected.insert(id, Expected { number, token, name, size: file.size, sha256: file.sha256.filter(|sum| !sum.is_empty()), state: State::Waits, tries: 0 });
        }
        let session = Arc::new(Session {
            key,
            id: secret(),
            ip,
            back: Place { ip, port: info.port.unwrap_or(PORT), fingerprint: Some(info.fingerprint) },
            who,
            what,
            size,
            got: AtomicU64::new(0),
            open: AtomicUsize::new(expected.len()),
            files: Mutex::new(expected),
            work: Mutex::new(Some(work)),
            busy: AtomicUsize::new(0),
            last: Mutex::new(Instant::now()),
            ended: AtomicBool::new(false),
            stop: watch::channel(None).0,
        });
        *locked(&self.slot) = Slot::Busy(session.clone());
        let accepted = Accepted { session_id: session.id.clone(), files: tokens };
        tokio::spawn(self.clone().watch(session));
        reply(StatusCode::OK, &accepted)
    }

    /// Says how far it is, and ends it when nothing comes any more. Only there while something comes in.
    async fn watch(self: Arc<Self>, session: Arc<Session>) {
        let mut stop = session.stop.subscribe();
        let mut told = u64::MAX;
        loop {
            let how = tokio::select! {
                how = stop.wait_for(Option::is_some) => how.ok().and_then(|how| *how),
                () = tokio::time::sleep(Duration::from_millis(500)) => None,
            };
            if session.ended.load(Relaxed) {
                return;
            }
            let quiet = if session.busy.load(Relaxed) == 0 { locked(&session.last).elapsed() } else { Duration::ZERO };
            // The line went with the last file. Who stops it says so on another line, which may take a moment.
            let over = (session.open.load(Relaxed) == 0 && quiet > Duration::from_secs(2)).then_some(How::Lost);
            if let Some(how) = how.or(over).or((quiet > self.limits.silence).then_some(How::Lost)) {
                return self.end(session, how).await;
            }
            let got = session.got.load(Relaxed);
            if got != told {
                told = got;
                let _ = self.events.send(Event::Coming { key: session.key, who: session.who.clone(), what: session.what.clone(), got, size: session.size });
            }
        }
    }

    /// What came whole goes to Downloads, unless somebody stopped it. The rest goes.
    async fn end(self: &Arc<Self>, session: Arc<Session>, how: How) {
        if session.ended.swap(true, Relaxed) {
            return;
        }
        session.stop.send_if_modified(|stop| stop.replace(how).is_none());
        if how == How::WeStopped {
            let (identity, to, way) = (self.identity.clone(), session.back.clone(), format!("/api/localsend/v2/cancel?sessionId={}", session.id));
            tokio::spawn(timeout(Duration::from_secs(4), async move {
                if let Ok(mut line) = call(&identity, &to, Duration::from_secs(3)).await {
                    let _ = line.say(&way, &serde_json::json!({}), SMALL).await;
                }
            }));
        }
        let server = self.clone();
        let _ = tokio::task::spawn_blocking(move || {
            let work = locked(&session.work).take();
            let mut missing = locked(&session.files).values().filter(|file| file.state != State::Whole).count();
            let mut made = Vec::new();
            if let Some(work) = &work
                && !matches!(how, How::TheyStopped | How::WeStopped)
            {
                match work.deliver(&server.downloads) {
                    Ok(all) => made = all,
                    Err(error) => {
                        eprintln!("the files could not be put into Downloads: {error}");
                        missing = locked(&session.files).len();
                    }
                }
            }
            drop(work);
            *locked(&server.slot) = Slot::Free;
            let _ = server.events.send(Event::Ended { key: session.key, who: session.who.clone(), what: session.what.clone(), made, missing, how });
        })
        .await;
    }

    fn cancel(&self, request: &Request<Incoming>, ip: IpAddr) -> Reply {
        let id = query(request, "sessionId");
        match (&*locked(&self.slot), id) {
            // The one who asks takes it back: there is no session yet, so none is named.
            (Slot::Asking { ip: asking, over }, None) if *asking == ip => over.notify_one(),
            (Slot::Busy(session), id) if session.ip == ip && id.as_deref().is_none_or(|id| id == session.id) => {
                session.stop.send_replace(Some(How::TheyStopped));
            }
            (_, Some(id)) => {
                let _ = self.stops.send((ip, id));
            }
            _ => {}
        }
        reply(StatusCode::OK, &serde_json::json!({}))
    }

    async fn upload(self: Arc<Self>, request: Request<Incoming>, ip: IpAddr) -> Reply {
        let wrong = || refuse(StatusCode::FORBIDDEN, "This file was not agreed on.");
        let (Some(id), Some(file), Some(token)) = (query(&request, "sessionId"), query(&request, "fileId"), query(&request, "token")) else {
            return refuse(StatusCode::BAD_REQUEST, "Something is missing in the address.");
        };
        let session = match &*locked(&self.slot) {
            Slot::Busy(session) if session.id == id && session.ip == ip => session.clone(),
            _ => return wrong(),
        };
        let (number, name, size, sum) = {
            let mut files = locked(&session.files);
            let Some(one) = files.get_mut(&file).filter(|one| one.token == token) else { return wrong() };
            if one.state != State::Waits {
                return refuse(StatusCode::CONFLICT, "This file has been sent already.");
            }
            one.state = State::Comes;
            one.tries += 1;
            (one.number, one.name.clone(), one.size, one.sha256.clone())
        };
        session.busy.fetch_add(1, Relaxed);
        let mut part = Part { session: session.clone(), file, number, got: 0, state: State::Failed };
        let said = request.headers().get("content-length").and_then(|length| length.to_str().ok()?.parse::<u64>().ok());
        let mut body = request.into_body();
        let result = if said.is_some_and(|said| said != size) { Err(Trouble::Size) } else { part.take(&mut body, size, sum, self.limits.silence).await };
        let result = result.and_then(|()| locked(&session.work).as_ref().ok_or(Trouble::Stopped)?.keep(number, &name).map_err(Trouble::Disk));
        if matches!(result, Err(Trouble::Size | Trouble::Disk(_))) {
            // A line that is closed while something still comes takes the answer with it: for a moment the rest is let in, to nowhere.
            tokio::spawn(timeout(Duration::from_secs(3), async move { while let Some(Ok(_)) = body.frame().await {} }));
        }
        let (mut full, mut gone) = (false, false);
        let answer = match result {
            Ok(()) => {
                part.state = State::Whole;
                reply(StatusCode::OK, &serde_json::json!({}))
            }
            Err(Trouble::Sum) => {
                if locked(&session.files).get(&part.file).is_some_and(|one| one.tries < 3) {
                    part.state = State::Waits;
                }
                refuse(StatusCode::UNPROCESSABLE_ENTITY, "The file did not arrive as it was sent.")
            }
            Err(Trouble::Size) => refuse(StatusCode::BAD_REQUEST, "The file is not as large as it was said."),
            Err(Trouble::Gone) => {
                gone = true;
                refuse(StatusCode::REQUEST_TIMEOUT, "The file did not come.")
            }
            Err(Trouble::Stopped) => refuse(StatusCode::CONFLICT, "It was stopped."),
            Err(Trouble::Disk(error)) => {
                eprintln!("a file could not be saved: {error}");
                full = matches!(error.kind(), io::ErrorKind::StorageFull | io::ErrorKind::QuotaExceeded);
                refuse(StatusCode::INTERNAL_SERVER_ERROR, if full { "The disk of this computer is full." } else { "This computer could not save the file." })
            }
        };
        drop(part);
        // After the last one everything is in Downloads before the sender hears that it has arrived.
        let stopped = *session.stop.borrow();
        if full {
            self.end(session, How::DiskFull).await;
        } else if let Some(how) = stopped {
            self.end(session, how).await;
        } else if session.open.load(Relaxed) == 0 && !gone {
            self.end(session, How::Through).await;
        }
        answer
    }
}

/// The turn of the one who asks. It ends with the question, however that ends.
struct Turn {
    server: Arc<Server>,
    open: Option<(u64, String, String)>,
}

impl Drop for Turn {
    fn drop(&mut self) {
        {
            let mut slot = locked(&self.server.slot);
            if matches!(*slot, Slot::Asking { .. }) {
                *slot = Slot::Free;
            }
        }
        if let Some((key, who, what)) = self.open.take() {
            let _ = self.server.events.send(Event::Withdrawn { key, who, what });
        }
    }
}

enum Trouble {
    Size,
    Sum,
    Gone,
    Stopped,
    Disk(io::Error),
}

/// One file while it comes. When it goes without having become whole, so does what came of it.
struct Part {
    session: Arc<Session>,
    file: String,
    number: usize,
    got: u64,
    state: State,
}

impl Part {
    async fn take(&mut self, body: &mut Incoming, size: u64, sum: Option<String>, silence: Duration) -> Result<(), Trouble> {
        let at = locked(&self.session.work).as_ref().ok_or(Trouble::Stopped)?.part(self.number);
        let mut file = std::fs::OpenOptions::new().write(true).create_new(true).open(&at).map_err(Trouble::Disk)?;
        let mut hash = sum.as_ref().map(|_| ring::digest::Context::new(&ring::digest::SHA256));
        let mut stop = self.session.stop.subscribe();
        let mut block: Vec<u8> = Vec::new();
        loop {
            let frame = tokio::select! {
                _ = stop.wait_for(Option::is_some) => return Err(Trouble::Stopped),
                frame = timeout(silence, body.frame()) => frame,
            };
            let (data, last) = match frame {
                Err(_) | Ok(Some(Err(_))) => return Err(Trouble::Gone),
                Ok(Some(Ok(frame))) => (frame.into_data().unwrap_or_default(), false),
                Ok(None) => (Bytes::new(), true),
            };
            self.got += data.len() as u64;
            self.session.got.fetch_add(data.len() as u64, Relaxed);
            *locked(&self.session.last) = Instant::now();
            if self.got > size {
                return Err(Trouble::Size);
            }
            block.extend_from_slice(&data);
            if block.len() >= BLOCK || (last && !block.is_empty()) {
                // The disk may take its time; nobody else waits for it.
                (file, hash, block) = tokio::task::spawn_blocking(move || {
                    if let Some(hash) = &mut hash {
                        hash.update(&block);
                    }
                    file.write_all(&block)?;
                    block.clear();
                    Ok((file, hash, block))
                })
                .await
                .unwrap_or_else(|_| Err(io::Error::other("the disk")))
                .map_err(Trouble::Disk)?;
            }
            if last {
                break;
            }
        }
        if self.got != size {
            return Err(Trouble::Size);
        }
        let arrived = hash.map(|hash| crate::wire::hex(hash.finish().as_ref()));
        if arrived.zip(sum).is_some_and(|(arrived, sum)| !arrived.eq_ignore_ascii_case(&sum)) { Err(Trouble::Sum) } else { Ok(()) }
    }
}

impl Drop for Part {
    fn drop(&mut self) {
        if self.state != State::Whole {
            self.session.got.fetch_sub(self.got, Relaxed);
            if let Some(work) = &*locked(&self.session.work) {
                let _ = std::fs::remove_file(work.part(self.number));
            }
        }
        if self.state != State::Waits {
            self.session.open.fetch_sub(1, Relaxed);
        }
        if let Some(one) = locked(&self.session.files).get_mut(&self.file) {
            one.state = std::mem::replace(&mut self.state, State::Failed);
        }
        *locked(&self.session.last) = Instant::now();
        self.session.busy.fetch_sub(1, Relaxed);
    }
}
