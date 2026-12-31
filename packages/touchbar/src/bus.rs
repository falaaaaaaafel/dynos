//! D-Bus, by its own messages and on the one thread of the bar: the players of music, the sensor for the finger, the lamps, and
//! what our apps say about what is selected in them.

use std::{
    collections::HashMap,
    os::fd::RawFd,
    time::Duration,
};

use dbus::{
    Message,
    arg::{PropMap, RefArg, Variant},
    channel::{BusType, Channel},
    message::MessageType,
};

use crate::scene::Media;

const PLAYER: &str = "org.mpris.MediaPlayer2.Player";
const PLACE: &str = "/org/mpris/MediaPlayer2";
const PLAYERS: &str = "org.mpris.MediaPlayer2.";
const PROPERTIES: &str = "org.freedesktop.DBus.Properties";
const BUS: &str = "org.freedesktop.DBus";

#[derive(Clone, Debug, PartialEq)]
pub enum Said {
    /// Something about the music changed.
    Media,
    TouchId(String),
    KeyLight,
    /// An app of ours: the process, and what it says, as JSON.
    Chosen(String, String),
}

enum Asked {
    Names,
    Owner(String),
    All(String),
    Place(String),
}

#[derive(Default)]
struct Player {
    name: String,
    track: String,
    media: Media,
    rate: f64,
    /// The one that began last is the one that is meant.
    turn: u64,
}

pub struct Bus {
    channel: Channel,
    asked: HashMap<u32, Asked>,
    players: HashMap<String, Player>,
    turn: u64,
}

fn call(to: &str, path: &str, face: &str, member: &str) -> Message {
    Message::method_call(&to.into(), &path.into(), &face.into(), &member.into())
}

impl Bus {
    fn open(kind: BusType, rules: &[&str]) -> Option<Self> {
        let mut channel = Channel::get_private(kind).ok()?;
        channel.set_watch_enabled(true);
        let me = Self { channel, asked: HashMap::new(), players: HashMap::new(), turn: 0 };
        for rule in rules {
            me.send(call(BUS, "/org/freedesktop/DBus", BUS, "AddMatch").append1(*rule));
        }
        Some(me)
    }

    /// The bus of the session.
    pub fn session() -> Option<Self> {
        let mut me = Self::open(BusType::Session, &[
            "type='signal',sender='org.freedesktop.DBus',member='NameOwnerChanged',arg0namespace='org.mpris.MediaPlayer2'",
            "type='signal',path='/org/mpris/MediaPlayer2',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged',arg0='org.mpris.MediaPlayer2.Player'",
            "type='signal',path='/org/mpris/MediaPlayer2',interface='org.mpris.MediaPlayer2.Player',member='Seeked'",
            "type='signal',path='/org/dynos/Menus',interface='org.dynos.Menus',member='Chosen'",
        ])?;
        me.ask(call(BUS, "/org/freedesktop/DBus", BUS, "ListNames"), Asked::Names);
        Some(me)
    }

    pub fn system() -> Option<Self> {
        Self::open(BusType::System, &[
            "type='signal',sender='org.kait2en.TouchId',path='/org/kait2en/TouchId',interface='org.kait2en.TouchId',member='Changed'",
            "type='signal',sender='org.freedesktop.UPower',path='/org/freedesktop/UPower/KbdBacklight',member='BrightnessChanged'",
        ])
    }

    fn send(&self, message: Message) -> u32 {
        let serial = self.channel.send(message).unwrap_or(0);
        self.channel.flush();
        serial
    }
    fn ask(&mut self, message: Message, what: Asked) {
        let serial = self.send(message);
        self.asked.insert(serial, what);
    }
    fn tell(&self, mut message: Message) {
        message.set_no_reply(true);
        self.send(message);
    }

    pub fn fd(&self) -> RawFd {
        self.channel.watch().fd
    }

    /// None: the bus is gone.
    pub fn read(&mut self, now: f64) -> Option<Vec<Said>> {
        self.channel.read_write(Some(Duration::ZERO)).ok()?;
        let mut all = vec![];
        while let Some(message) = self.channel.pop_message() {
            all.extend(self.heard(&message, now));
        }
        all.dedup();
        Some(all)
    }

    fn heard(&mut self, m: &Message, now: f64) -> Option<Said> {
        if matches!(m.msg_type(), MessageType::MethodReturn | MessageType::Error) {
            let asked = self.asked.remove(&m.get_reply_serial()?)?;
            if m.msg_type() == MessageType::Error {
                return None;
            }
            return self.answered(asked, m, now);
        }
        let from = m.sender()?.to_string();
        match &*m.member()? {
            "NameOwnerChanged" => {
                let (name, old, new) = m.get3::<String, String, String>();
                let (name, old, new) = (name?, old?, new?);
                let gone = !old.is_empty() && self.players.remove(&old).is_some();
                if !new.is_empty() {
                    self.meet(name, new);
                }
                gone.then_some(Said::Media)
            }
            "PropertiesChanged" => {
                let (_, changed) = m.get2::<String, PropMap>();
                self.players.contains_key(&from).then_some(())?;
                self.learn(&from, &changed?, now);
                Some(Said::Media)
            }
            "Seeked" => {
                let player = self.players.get_mut(&from)?;
                (player.media.place, player.media.since) = (m.get1::<i64>()? as f64 / 1e6, now);
                Some(Said::Media)
            }
            "Changed" => Some(Said::TouchId(m.get1()?)),
            "BrightnessChanged" => Some(Said::KeyLight),
            "Chosen" => Some(Said::Chosen(from, m.get1()?)),
            _ => None,
        }
    }

    fn meet(&mut self, name: String, owner: String) {
        // playerctld only repeats the others.
        if !name.starts_with(PLAYERS) || name.ends_with(".playerctld") {
            return;
        }
        self.players.insert(owner.clone(), Player { name: name.clone(), rate: 1.0, ..Player::default() });
        self.ask(call(&name, PLACE, PROPERTIES, "GetAll").append1(PLAYER), Asked::All(owner));
    }

    fn answered(&mut self, asked: Asked, m: &Message, now: f64) -> Option<Said> {
        match asked {
            Asked::Names => {
                for name in m.get1::<Vec<String>>()?.into_iter().filter(|n| n.starts_with(PLAYERS)) {
                    self.ask(call(BUS, "/org/freedesktop/DBus", BUS, "GetNameOwner").append1(&name), Asked::Owner(name));
                }
                None
            }
            Asked::Owner(name) => {
                self.meet(name, m.get1()?);
                None
            }
            Asked::All(owner) => {
                self.learn(&owner, &m.get1::<PropMap>()?, now);
                Some(Said::Media)
            }
            Asked::Place(owner) => {
                let place = m.get1::<Variant<i64>>()?.0;
                let player = self.players.get_mut(&owner)?;
                (player.media.place, player.media.since) = (place as f64 / 1e6, now);
                Some(Said::Media)
            }
        }
    }

    fn learn(&mut self, owner: &str, new: &PropMap, now: f64) {
        let Some(player) = self.players.get_mut(owner) else { return };
        let flag = |name: &str, old: bool| new.get(name).and_then(|v| v.0.as_i64()).map_or(old, |v| v != 0);
        let m = &mut player.media;
        (m.seeks, m.next, m.previous) = (flag("CanSeek", m.seeks), flag("CanGoNext", m.next), flag("CanGoPrevious", m.previous));
        let mut look = false;
        if let Some(status) = new.get("PlaybackStatus").and_then(|v| v.0.as_str().map(str::to_string)) {
            let plays = status == "Playing";
            if plays != m.playing {
                (m.place, m.since, m.playing) = (m.now(now), now, plays);
                look = true;
                if plays {
                    self.turn += 1;
                    player.turn = self.turn;
                }
            }
        }
        if let Some(rate) = new.get("Rate").and_then(|v| v.0.as_f64()) {
            player.rate = rate;
        }
        if let Some(about) = new.get("Metadata") {
            let mut track = String::new();
            let (mut title, mut artist, mut length) = (String::new(), String::new(), 0.0);
            let mut pairs = about.0.as_iter().into_iter().flatten();
            while let (Some(key), Some(value)) = (pairs.next(), pairs.next()) {
                match key.as_str().unwrap_or("") {
                    "xesam:title" => title = text(value),
                    "xesam:artist" => artist = text(value),
                    "mpris:length" => length = value.as_i64().or_else(|| value.as_iter().and_then(|mut i| i.next().and_then(|v| v.as_i64()))).unwrap_or(0) as f64 / 1e6,
                    "mpris:trackid" => track = text(value),
                    _ => {}
                }
            }
            if title != m.title || track != player.track {
                (m.place, m.since) = (0.0, now);
                look = true;
            }
            (m.title, m.artist, m.length, player.track) = (title, artist, length, track);
        }
        if look {
            let name = player.name.clone();
            self.ask(call(&name, PLACE, PROPERTIES, "Get").append2(PLAYER, "Position"), Asked::Place(owner.to_string()));
        }
    }

    fn front(&self) -> Option<&Player> {
        self.players.values().filter(|p| !p.media.title.is_empty()).max_by_key(|p| (p.media.playing, p.turn))
    }
    pub fn media(&self) -> Option<Media> {
        self.front().map(|p| p.media.clone())
    }

    pub fn play(&self, what: &str) {
        if let Some(player) = self.front() {
            self.tell(call(&player.name, PLACE, PLAYER, what));
        }
    }
    /// To a part of the song, 0 to 1.
    pub fn seek(&mut self, to: f64, now: f64) {
        let Some(owner) = self.players.iter().filter(|(_, p)| !p.media.title.is_empty()).max_by_key(|(_, p)| (p.media.playing, p.turn)).map(|(o, _)| o.clone()) else { return };
        let Some(player) = self.players.get_mut(&owner) else { return };
        let was = player.media.now(now);
        (player.media.place, player.media.since) = (to * player.media.length, now);
        let (name, track, place) = (player.name.clone(), player.track.clone(), player.media.place);
        // SetPosition needs the name of the song; a player that gives none is moved by the difference.
        match dbus::Path::new(track) {
            Ok(track) if &*track != "/" && &*track != "/org/mpris/MediaPlayer2/TrackList/NoTrack" => self.tell(call(&name, PLACE, PLAYER, "SetPosition").append2(track, (place * 1e6) as i64)),
            _ => self.tell(call(&name, PLACE, PLAYER, "Seek").append1(((place - was) * 1e6) as i64)),
        }
    }

    /// The person at the Mac may set its lamps through the login manager. (On the bus of the system.)
    pub fn lamp(&self, kind: &str, name: &str, value: u32) {
        self.tell(call("org.freedesktop.login1", "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session", "SetBrightness").append3(kind, name, value));
    }
}

fn text(value: &dyn RefArg) -> String {
    if let Some(text) = value.as_str() {
        return text.to_string();
    }
    // A list, or something in an envelope.
    value.as_iter().map(|all| all.map(text).filter(|t| !t.is_empty()).collect::<Vec<_>>().join(", ")).unwrap_or_default()
}
