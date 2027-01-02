//! What the share panel hears from the service: who is there, and who has stopped something that they get. Over a socket that only this
//! person can open; a line of JSON for everything.

use crate::find::Peer;
use crate::serve::Server;
use serde::{Deserialize, Serialize};
use std::net::IpAddr;
use std::path::Path;
use std::sync::Arc;
use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt, BufReader};
use tokio::net::{UnixListener, UnixStream};

#[derive(Debug, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Wish {
    Browse,
    Stops,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum News {
    Receivers(Vec<Peer>),
    Stopped(IpAddr, String),
}

#[derive(Debug, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Heard {
    Receivers(serde::de::IgnoredAny),
    Stopped(IpAddr, String),
}

pub async fn run(server: Arc<Server>, at: &Path) -> std::io::Result<()> {
    let _ = std::fs::remove_file(at);
    let listener = UnixListener::bind(at)?;
    loop {
        let (stream, _) = listener.accept().await?;
        // SAFETY: asks for our own number, which cannot fail.
        if stream.peer_cred().is_ok_and(|who| who.uid() == unsafe { libc::getuid() }) {
            tokio::spawn(talk(server.clone(), stream));
        }
    }
}

/// Counts as somebody who looks, as long as it is there.
struct Looking(Arc<Server>);

impl Drop for Looking {
    fn drop(&mut self) {
        self.0.peers.looking.send_modify(|n| *n -= 1);
    }
}

async fn talk(server: Arc<Server>, stream: UnixStream) {
    let (read, mut write) = stream.into_split();
    let mut read = BufReader::new(read.take(4096));
    let mut line = String::new();
    if read.read_line(&mut line).await.is_err() {
        return;
    }
    let mut end = [0u8; 1];
    match serde_json::from_str(&line) {
        Ok(Wish::Browse) => {
            let mut changed = server.peers.changed.subscribe();
            server.peers.looking.send_modify(|n| *n += 1);
            let _looking = Looking(server.clone());
            loop {
                let news = News::Receivers(server.peers.list());
                if tell(&mut write, &news).await.is_err() {
                    return;
                }
                tokio::select! {
                    changed = changed.changed() => if changed.is_err() { return },
                    _ = read.read(&mut end) => return,
                }
            }
        }
        Ok(Wish::Stops) => {
            let mut stops = server.stops.subscribe();
            loop {
                let (ip, session) = tokio::select! {
                    stop = stops.recv() => match stop { Ok(stop) => stop, Err(_) => continue },
                    _ = read.read(&mut end) => return,
                };
                if tell(&mut write, &News::Stopped(ip, session)).await.is_err() {
                    return;
                }
            }
        }
        Err(_) => {}
    }
}

async fn tell(write: &mut (impl AsyncWriteExt + Unpin), news: &News) -> std::io::Result<()> {
    let mut line = serde_json::to_vec(news)?;
    line.push(b'\n');
    write.write_all(&line).await
}

/// The other end: everything that the service says from now on.
pub async fn listen(at: &Path, wish: &Wish) -> std::io::Result<(tokio::io::Lines<BufReader<tokio::net::unix::OwnedReadHalf>>, tokio::net::unix::OwnedWriteHalf)> {
    let (read, mut write) = UnixStream::connect(at).await?.into_split();
    write.write_all(format!("{}\n", serde_json::to_string(wish)?).as_bytes()).await?;
    Ok((BufReader::new(read).lines(), write))
}
