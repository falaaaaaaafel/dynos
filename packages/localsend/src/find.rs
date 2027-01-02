//! Who is there. While somebody here looks for a device, this computer calls out to everybody on the network, and who hears it answers.
//! Otherwise it is silent, and answers others who call.

use crate::call::{Place, register};
use crate::net::{Changes, Link, around, group, links, local};
use crate::serve::{Server, locked};
use crate::wire::{Info, PORT, plain};
use serde::Serialize;
use std::collections::HashMap;
use std::net::{IpAddr, SocketAddr};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use tokio::sync::{Semaphore, watch};

/// Somebody who was not heard again for so long is gone. Calls go out more often than that.
const GONE: Duration = Duration::from_secs(25);
const AGAIN: Duration = Duration::from_secs(8);
const MOST: usize = 64;

#[derive(Clone, Debug, PartialEq, Serialize)]
pub struct Peer {
    /// ADDRESS:PORT/FINGERPRINT, which is all that sending needs
    pub id: String,
    pub name: String,
    /// mobile, desktop, web, headless or server
    pub kind: &'static str,
    pub model: String,
}

#[derive(Default)]
pub struct Peers {
    all: Mutex<HashMap<String, (Peer, Instant)>>,
    pub changed: watch::Sender<u64>,
    /// How many look at them now
    pub looking: watch::Sender<usize>,
}

impl Peers {
    pub fn add(&self, info: &Info, ip: IpAddr, own: &str) {
        let print = info.fingerprint.to_ascii_uppercase();
        let name = plain(&info.alias, 40);
        if print.len() != 64 || !print.bytes().all(|b| b.is_ascii_hexdigit()) || print == own || name.is_empty() || !local(ip) {
            return;
        }
        // One that does not encrypt cannot prove who it is. It is not shown, so nobody sends to it by mistake.
        if info.protocol.as_deref().is_some_and(|protocol| !protocol.eq_ignore_ascii_case("https")) {
            return;
        }
        let at = SocketAddr::new(ip, info.port.unwrap_or(PORT));
        let peer = Peer { id: format!("{at}/{print}"), name, kind: info.kind(), model: plain(info.device_model.as_deref().unwrap_or(""), 40) };
        let mut all = locked(&self.all);
        if all.len() >= MOST && !all.contains_key(&print) {
            return;
        }
        let was = all.insert(print, (peer.clone(), Instant::now()));
        drop(all);
        if was.is_none_or(|(was, _)| was != peer) {
            self.changed.send_modify(|n| *n += 1);
        }
    }

    pub fn list(&self) -> Vec<Peer> {
        let mut list: Vec<Peer> = locked(&self.all).values().map(|(peer, _)| peer.clone()).collect();
        list.sort_by(|a, b| (a.name.to_lowercase(), &a.id).cmp(&(b.name.to_lowercase(), &b.id)));
        list
    }

    fn forget(&self, age: Duration) {
        let mut all = locked(&self.all);
        let before = all.len();
        all.retain(|_, (_, seen)| seen.elapsed() < age);
        if all.len() != before {
            drop(all);
            self.changed.send_modify(|n| *n += 1);
        }
    }
}

/// The address of a peer, as it stands in its id
pub fn place(id: &str) -> Option<Place> {
    let (at, print) = id.split_once('/')?;
    let at: SocketAddr = at.parse().ok()?;
    (local(at.ip()) && print.len() == 64).then(|| Place { ip: at.ip(), port: at.port(), fingerprint: Some(print.to_string()) })
}

/// Answers and calls until the end. `port`: of our own server, and of the group.
pub async fn run(server: Arc<Server>, port: u16) -> std::io::Result<()> {
    let changes = Changes::new()?;
    let calls = Arc::new(Semaphore::new(32));
    let mut looking = server.peers.looking.subscribe();
    let mut answered: HashMap<IpAddr, Instant> = HashMap::new();
    let mut buffer = vec![0u8; 8192];
    loop {
        let links = links();
        let socket = group(port, &links)?;
        // A network that is new: who is there hears that we are, and answers.
        shout(&server, &socket, port, &links).await;
        let mut started: Option<Instant> = None;
        let (mut shouts, mut scans) = (0u32, 0u32);
        loop {
            // While somebody looks: three calls in a row, as one is easily lost, then now and then.
            let wait = match started {
                Some(start) => (start + match shouts { 0 => Duration::ZERO, 1 => Duration::from_millis(500), 2 => Duration::from_secs(2), n => AGAIN * (n - 2) }).saturating_duration_since(Instant::now()),
                None => Duration::from_secs(1 << 30),
            };
            tokio::select! {
                () = changes.next() => {
                    if self::links() != links { break }
                }
                changed = looking.changed() => {
                    if changed.is_err() { return Ok(()) }
                    started = match (*looking.borrow_and_update(), started) { (0, _) => None, (_, None) => { (shouts, scans) = (0, 0); Some(Instant::now()) } (_, was) => was };
                    if started.is_none() { server.peers.forget(GONE) }
                }
                () = tokio::time::sleep(wait) => {
                    shout(&server, &socket, port, &links).await;
                    shouts += 1;
                    server.peers.forget(GONE);
                    // Networks that carry no calls to everybody (many routers, and phones that save power): each neighbour is asked.
                    if server.peers.list().is_empty() && shouts >= 3 && (shouts - 3) % 4 == 0 && scans < 20 {
                        scans += 1;
                        for link in &links { tokio::spawn(scan(server.clone(), link.clone(), port)); }
                    }
                }
                got = socket.recv_from(&mut buffer) => {
                    let Ok((length, from)) = got else { tokio::time::sleep(Duration::from_millis(200)).await; continue };
                    let Ok(info) = serde_json::from_slice::<Info>(&buffer[..length]) else { continue };
                    let ip = from.ip();
                    if !local(ip) || info.fingerprint.eq_ignore_ascii_case(&server.identity.fingerprint) { continue }
                    server.peers.add(&info, ip, &server.identity.fingerprint);
                    if info.announce == Some(false) { continue }
                    // Each call comes three times; one answer a second is enough.
                    answered.retain(|_, when| when.elapsed() < Duration::from_secs(1));
                    if answered.len() >= 256 || answered.contains_key(&ip) { continue }
                    answered.insert(ip, Instant::now());
                    let Ok(turn) = calls.clone().try_acquire_owned() else { continue };
                    let (server, words) = (server.clone(), own(&server, port, Some(false)));
                    let secure = info.protocol.as_deref().is_none_or(|protocol| protocol.eq_ignore_ascii_case("https"));
                    let to = Place { ip, port: info.port.unwrap_or(PORT), fingerprint: Some(info.fingerprint.clone()) };
                    let spare = socket2::SockRef::from(&socket).try_clone().ok().and_then(|copy| tokio::net::UdpSocket::from_std(copy.into()).ok());
                    tokio::spawn(async move {
                        let _turn = turn;
                        let me = Info { announce: None, ..words.clone() };
                        if secure && register(&server.identity, &to, &me, Duration::from_secs(3)).await.is_ok() { return }
                        // It cannot be called: the answer goes to everybody.
                        if let (Some(socket), Ok(words)) = (spare, serde_json::to_vec(&words)) {
                            let _ = socket.send_to(&words, (crate::wire::GROUP, port)).await;
                        }
                    });
                }
            }
        }
    }
}

fn own(server: &Server, port: u16, announce: Option<bool>) -> Info {
    Info { port: Some(port), protocol: Some("https".into()), announce, ..server.me() }
}

async fn shout(server: &Server, socket: &tokio::net::UdpSocket, port: u16, links: &[Link]) {
    if let Ok(words) = serde_json::to_vec(&own(server, port, Some(true))) {
        crate::net::announce(socket, port, links, &words).await;
    }
}

/// Asks each neighbour on a link, a few at a time.
async fn scan(server: Arc<Server>, link: Link, port: u16) {
    let places = Arc::new(Semaphore::new(40));
    let me = own(&server, port, None);
    for ip in around(&link) {
        let Ok(turn) = places.clone().acquire_owned().await else { return };
        if *server.peers.looking.borrow() == 0 {
            return;
        }
        let (server, me) = (server.clone(), me.clone());
        tokio::spawn(async move {
            let _turn = turn;
            let to = Place { ip: ip.into(), port, fingerprint: None };
            if let Ok(info) = register(&server.identity, &to, &me, Duration::from_millis(1500)).await {
                server.peers.add(&Info { port: Some(port), protocol: Some("https".into()), ..info }, to.ip, &server.identity.fingerprint);
            }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn who_is_shown() {
        let peers = Peers::default();
        let print = "AB".repeat(32);
        let info = Info { alias: "Ada's\n phone".into(), fingerprint: print.to_lowercase(), device_type: Some("mobile".into()), ..Info::default() };
        let ip: IpAddr = "192.168.1.7".parse().unwrap();
        peers.add(&info, ip, "own");
        peers.add(&info, ip, "own");
        assert_eq!(*peers.changed.borrow(), 1);
        let list = peers.list();
        assert_eq!((list.len(), list[0].name.as_str(), list[0].kind), (1, "Ada's phone", "mobile"));
        assert_eq!(place(&list[0].id), Some(Place { ip, port: PORT, fingerprint: Some(print.clone()) }));
        // Not ourselves, nobody from outside, nobody without a name or encryption, no fingerprint that is none
        peers.add(&info, ip, &print);
        for (info, ip) in [
            (Info { fingerprint: "CD".repeat(32), ..info.clone() }, "8.8.8.8"),
            (Info { fingerprint: "CD".repeat(32), alias: "\u{200b}".into(), ..info.clone() }, "192.168.1.8"),
            (Info { fingerprint: "CD".repeat(32), protocol: Some("http".into()), ..info.clone() }, "192.168.1.8"),
            (Info { fingerprint: "../x".into(), ..info.clone() }, "192.168.1.8"),
        ] {
            peers.add(&info, ip.parse().unwrap(), "own");
        }
        assert_eq!(peers.list().len(), 1);
        for n in 0..200 {
            peers.add(&Info { fingerprint: format!("{n:064}"), ..info.clone() }, ip, "own");
        }
        assert_eq!(peers.list().len(), MOST);
        peers.forget(Duration::ZERO);
        assert!(peers.list().is_empty());
        for wrong in ["", "192.168.1.7:1", "8.8.8.8:53317/", "x:1/y", &format!("8.8.8.8:1/{print}")] {
            assert_eq!(place(wrong), None, "{wrong}");
        }
        assert!(place(&format!("[fe80::1]:53317/{print}")).is_some());
    }
}
