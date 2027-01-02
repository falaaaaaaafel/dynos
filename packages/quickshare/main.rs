//! Quick Share with Android phones, as lines of JSON for /usr/local/bin/dynos-quickshare, which asks the person and puts files away.
//!   dynos-quickshared browse                  who is there, whenever that changes, until the input ends
//!   dynos-quickshared send ADDRESS NAME FILE... each step; ends with it
//!   dynos-quickshared receive FOLDER NAME     what wants to come in; the input answers {"id": …, "yes": true}. Ends with the input.
//! It listens on the network only in `receive`. Files get numbers as names in FOLDER; what the sender calls them is only told.
use std::collections::BTreeMap;

use anyhow::{Result, bail};
use rqs_lib::channel::{ChannelMessage, Message, TransferAction, TransferKind};
use rqs_lib::hdl::MDnsDiscovery;
use rqs_lib::hdl::info::TransferPayload;
use rqs_lib::manager::TcpServer;
use rqs_lib::{OutboundPayload, RQS, SendInfo, TransferState, Visibility};
use serde_json::{Value, json};
use tokio::io::{AsyncBufReadExt, BufReader, Lines, Stdin, stdin};
use tokio::net::TcpListener;
use tokio::sync::{broadcast, mpsc};
use tokio::time::{Duration, Instant, interval};
use tokio_util::sync::CancellationToken;

/// A phone looks for only a moment after its panel opens: so often it is told again that this computer is here.
const AGAIN: Duration = Duration::from_secs(15);
/// Nobody reads more steps than that.
const STEP: Duration = Duration::from_millis(200);
/// More than any disk: a size like that is a mistake or a trick.
const MOST: u64 = 1 << 50;
/// Where phones come in: the firewall lets this one through (usr/share/dynos/firewall.nft).
const PORT: u16 = 8772;

fn say(what: Value) {
    println!("{what}");
}

fn lines() -> Lines<BufReader<Stdin>> {
    BufReader::new(stdin()).lines()
}

async fn browse() -> Result<()> {
    let (found, mut heard) = broadcast::channel(50);
    let stop = CancellationToken::new();
    tokio::spawn(MDnsDiscovery::new(found)?.run(stop.clone()));
    let (mut input, mut there) = (lines(), BTreeMap::new());
    say(json!({"receivers": []}));
    loop {
        tokio::select! {
            line = input.next_line() => if !matches!(line, Ok(Some(_))) { break },
            one = heard.recv() => {
                let Ok(one) = one else { continue };
                match one.name {
                    Some(name) if one.present == Some(true) => { there.insert(one.id, name); }
                    _ => { there.remove(&one.id); }
                }
                say(json!({"receivers": there.iter().map(|(id, name)| json!({"id": id, "name": name})).collect::<Vec<_>>()}));
            }
        }
    }
    stop.cancel();
    Ok(())
}

async fn send(address: String, name: String, files: Vec<String>) -> Result<()> {
    for file in &files {
        if !std::fs::metadata(file)?.is_file() {
            bail!("Only files can be sent.");
        }
    }
    // The library sends from the object that also listens; this one listens only to this computer, and nobody asks it.
    let (tell, mut heard) = broadcast::channel(1000);
    let (_keep, orders) = mpsc::channel(1);
    let server = TcpServer::new(*b"dynO", TcpListener::bind("127.0.0.1:0").await?, tell, orders)?;
    let info = SendInfo { id: address.clone(), name, addr: address, ob: OutboundPayload::Files(files) };
    let going = server.connect(CancellationToken::new(), info);
    tokio::pin!(going);
    let (mut code, mut last, mut over) = (false, Instant::now() - STEP, false);
    loop {
        let message: ChannelMessage = tokio::select! {
            result = &mut going, if !over => { result?; over = true; continue }
            message = heard.recv() => match message { Ok(m) => m, Err(broadcast::error::RecvError::Lagged(_)) => continue, Err(_) => break },
            // Everything that it had to say is read by now.
            () = tokio::time::sleep(STEP), if over => break,
        };
        let Message::Client(client) = message.msg else { continue };
        if client.kind != TransferKind::Outbound { continue }
        if let Some(data) = &client.metadata {
            if let (false, Some(pin)) = (code, &data.pin_code) {
                code = true;
                say(json!({"code": pin}));
            }
        }
        match client.state {
            Some(TransferState::SendingFiles) => if let Some(data) = client.metadata && (last.elapsed() >= STEP || data.ack_bytes == data.total_bytes) {
                last = Instant::now();
                say(json!({"accepted": true, "sent": data.ack_bytes, "total": data.total_bytes}));
            },
            Some(TransferState::Finished) => { say(json!({"done": true})); return Ok(()) }
            Some(TransferState::Rejected) => bail!("The other side declined."),
            Some(TransferState::Cancelled) => bail!("The other side stopped it."),
            Some(TransferState::Disconnected) => bail!("The connection ended."),
            _ => {}
        }
    }
    bail!("The connection ended.")
}

async fn receive(folder: String, name: String) -> Result<()> {
    // Another program has it, or a second person who is logged in: then any port, which a firewall may close.
    let port = std::net::TcpListener::bind(("0.0.0.0", PORT)).is_ok().then_some(PORT.into());
    let mut service = RQS::new(Visibility::Visible, port, Some(folder.into()), Some(name));
    let mut heard = service.message_sender.subscribe();
    let (_orders, _nearby) = service.run().await?;
    say(json!({"port": service.port_number}));
    let (mut input, mut again, mut last) = (lines(), interval(AGAIN), BTreeMap::<String, Instant>::new());
    loop {
        tokio::select! {
            line = input.next_line() => {
                let Ok(Some(line)) = line else { break };
                let said: Value = serde_json::from_str(&line).unwrap_or_default();
                if let Some(id) = said["id"].as_str() {
                    let action = if said["yes"] == true { TransferAction::ConsentAccept } else if last.contains_key(id) { TransferAction::TransferCancel } else { TransferAction::ConsentDecline };
                    let _ = service.message_sender.send(ChannelMessage { id: id.into(), msg: Message::Lib { action } });
                }
            }
            _ = again.tick() => service.change_visibility(Visibility::Visible),
            message = heard.recv() => {
                let message = match message { Ok(m) => m, Err(broadcast::error::RecvError::Lagged(_)) => continue, Err(_) => break };
                let Message::Client(client) = message.msg else { continue };
                if client.kind != TransferKind::Inbound { continue }
                let (id, data) = (message.id, client.metadata);
                match (client.state, data) {
                    (Some(TransferState::WaitingForUserConsent), Some(data)) => {
                        let Some(TransferPayload::Files(files)) = data.payload.filter(|_| data.total_bytes < MOST) else {
                            // A text, a link or a network: the panel is for files. Nothing is taken without a question.
                            let _ = service.message_sender.send(ChannelMessage { id, msg: Message::Lib { action: TransferAction::ConsentDecline } });
                            continue;
                        };
                        say(json!({"ask": id, "from": data.source.map(|s| s.name), "code": data.pin_code, "files": files, "size": data.total_bytes}));
                    }
                    (Some(TransferState::ReceivingFiles), Some(data)) => {
                        let due = last.get(&id).is_none_or(|t| t.elapsed() >= STEP);
                        if due {
                            last.insert(id.clone(), Instant::now());
                            say(json!({"got": id, "bytes": data.ack_bytes, "total": data.total_bytes}));
                        }
                    }
                    (Some(TransferState::Finished), _) => { last.remove(&id); say(json!({"done": id})) }
                    (Some(TransferState::Rejected | TransferState::Cancelled | TransferState::Disconnected), _) => { last.remove(&id); say(json!({"ended": id})) }
                    _ => {}
                }
            }
        }
    }
    tokio::time::timeout(Duration::from_secs(2), service.stop()).await.ok();
    Ok(())
}

#[tokio::main(worker_threads = 2)]
async fn main() {
    let mut words = std::env::args().skip(1);
    let result = match (words.next().as_deref(), words.next(), words.next(), words.collect::<Vec<_>>()) {
        (Some("browse"), None, None, _) => browse().await,
        (Some("send"), Some(address), Some(name), files) if !files.is_empty() => send(address, name, files).await,
        (Some("receive"), Some(folder), Some(name), rest) if rest.is_empty() => receive(folder, name).await,
        _ => Err(anyhow::anyhow!("browse | send ADDRESS NAME FILE... | receive FOLDER NAME")),
    };
    // Reading from the input has a thread of its own, which would keep this alive.
    std::process::exit(match result {
        Ok(()) => 0,
        Err(error) => { say(json!({"error": error.to_string()})); 1 }
    });
}
