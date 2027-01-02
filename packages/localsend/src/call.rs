//! Calls to another device.

use crate::cert::{Identity, fingerprint};
use crate::net::watched;
use crate::wire::{Info, SMALL};
use bytes::Bytes;
use http_body_util::{BodyExt, Full, Limited, combinators::UnsyncBoxBody};
use hyper::client::conn::http1::SendRequest;
use hyper::{Method, Request, StatusCode};
use hyper_util::rt::TokioIo;
use rustls::pki_types::ServerName;
use serde::Serialize;
use std::io;
use std::net::IpAddr;
use std::time::Duration;
use tokio::net::TcpStream;
use tokio::time::timeout;

pub type Body = UnsyncBoxBody<Bytes, io::Error>;

/// Where a device is. Its fingerprint when it is known: then nobody else can take its place.
#[derive(Clone, Debug, PartialEq)]
pub struct Place {
    pub ip: IpAddr,
    pub port: u16,
    pub fingerprint: Option<String>,
}

pub struct Line {
    ask: SendRequest<Body>,
    host: String,
    /// Who answered
    pub fingerprint: String,
}

/// Everything takes at most `wait`: the connection, and the proof of who it is.
pub async fn call(identity: &Identity, to: &Place, wait: Duration) -> io::Result<Line> {
    timeout(wait, async {
        let stream = TcpStream::connect((to.ip, to.port)).await?;
        watched(&stream)?;
        let secure = tokio_rustls::TlsConnector::from(identity.client(to.fingerprint.as_deref())).connect(ServerName::IpAddress(to.ip.into()), stream).await?;
        let cert = secure.get_ref().1.peer_certificates().and_then(|all| all.first()).ok_or_else(|| io::Error::other("no certificate"))?;
        let fingerprint = fingerprint(cert);
        let (ask, line) = hyper::client::conn::http1::handshake(TokioIo::new(secure)).await.map_err(io::Error::other)?;
        tokio::spawn(line);
        let host = match to.ip {
            IpAddr::V4(ip) => format!("{ip}:{}", to.port),
            IpAddr::V6(ip) => format!("[{ip}]:{}", to.port),
        };
        Ok(Line { ask, host, fingerprint })
    })
    .await
    .unwrap_or_else(|_| Err(io::ErrorKind::TimedOut.into()))
}

impl Line {
    /// False: the other side has closed it since.
    pub async fn free(&mut self) -> bool {
        self.ask.ready().await.is_ok()
    }

    /// The answer, of which at most `most` bytes are read.
    pub async fn post(&mut self, way: &str, length: Option<u64>, body: Body, most: usize) -> io::Result<(StatusCode, Bytes)> {
        let mut request = Request::builder().method(Method::POST).uri(way).header("host", &self.host);
        request = match length {
            Some(length) => request.header("content-type", "application/octet-stream").header("content-length", length),
            None => request.header("content-type", "application/json"),
        };
        let answer = self.ask.send_request(request.body(body).map_err(io::Error::other)?).await.map_err(io::Error::other)?;
        let status = answer.status();
        let body = Limited::new(answer.into_body(), most).collect().await.map_err(io::Error::other)?;
        Ok((status, body.to_bytes()))
    }

    pub async fn say(&mut self, way: &str, what: &impl Serialize, most: usize) -> io::Result<(StatusCode, Bytes)> {
        self.post(way, None, full(serde_json::to_vec(what)?), most).await
    }
}

pub fn full(bytes: impl Into<Bytes>) -> Body {
    Full::new(bytes.into()).map_err(|never| match never {}).boxed_unsync()
}

/// Says who we are, and hears who is there.
pub async fn register(identity: &Identity, to: &Place, me: &Info, wait: Duration) -> io::Result<Info> {
    timeout(wait + Duration::from_secs(2), async {
        let mut line = call(identity, to, wait).await?;
        let (status, answer) = line.say("/api/localsend/v2/register", me, SMALL).await?;
        let mut info: Info = serde_json::from_slice(&answer)?;
        if !status.is_success() || info.alias.is_empty() {
            return Err(io::Error::other("this is no LocalSend"));
        }
        // What counts is what it can prove.
        info.fingerprint = line.fingerprint;
        Ok(info)
    })
    .await
    .unwrap_or_else(|_| Err(io::ErrorKind::TimedOut.into()))
}
