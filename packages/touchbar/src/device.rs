//! The parts of the Mac: the panel, its lamp, the digitizer, the click of the trackpad, the keys that the bar presses, and fn.
//!
//! The panel (first made for tiny-dfr, MIT, by WhatAmISupposedToPutHere), the lamp and the clicks are taken over from the Touch
//! Bar of KaiT2en, GPL-3.0-or-later, Copyright (C) 2026 André Eikmeyer.

use std::{
    fs::{self, File, OpenOptions},
    io::{Read, Seek, SeekFrom, Write},
    os::{
        fd::{AsFd, AsRawFd, BorrowedFd, RawFd},
        unix::fs::OpenOptionsExt,
    },
    path::{Path, PathBuf},
    sync::mpsc::{self, Sender},
    thread,
    time::{Duration, Instant},
};

use drm::{
    ClientCapability, Device as DrmDevice,
    buffer::DrmFourcc,
    control::{AtomicCommitFlags, ClipRect, Device as ControlDevice, ResourceHandle, atomic, connector, dumbbuffer::DumbBuffer, framebuffer, property},
};

pub type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;

// ---- the panel ----

struct Card(File);
impl AsFd for Card {
    fn as_fd(&self) -> BorrowedFd<'_> {
        self.0.as_fd()
    }
}
impl ControlDevice for Card {}
impl DrmDevice for Card {}

pub struct Panel {
    card: Card,
    buffer: DumbBuffer,
    framebuffer: framebuffer::Handle,
    stride: usize,
    pub width: usize,
    pub height: usize,
}

/// The panel, and nobody else draws on it: who asks for that has to be the one who opened it.
pub fn card() -> Result<File> {
    let path = fs::read_dir("/sys/class/drm").ok().and_then(|all| all.flatten().find_map(|entry| {
        let name = entry.file_name().into_string().ok()?;
        name.strip_prefix("card")?.parse::<u32>().ok()?;
        let driver = fs::read_link(entry.path().join("device/driver")).ok()?;
        matches!(driver.file_name()?.to_str()?, "t2bdrm" | "appletbdrm" | "adp").then(|| Path::new("/dev/dri").join(name))
    })).ok_or("the Touch Bar shows no picture yet")?;
    let card = Card(OpenOptions::new().read(true).write(true).open(path)?);
    card.acquire_master_lock()?;
    Ok(card.0)
}

/// Is the request for so many columns made of whole USB packets? The driver (t2bdrm: 48 bytes, the picture with 12 before it, 80
/// after it, filled up to 16) ends such a one with an empty packet, and there the bar stops for good.
fn whole_packets(columns: usize, rows: usize) -> bool {
    (48 + 12 + columns * rows * 3 + 80usize).next_multiple_of(16).is_multiple_of(512)
}

/// The columns to send for a change from `left` to `right`: one more where the bar would stop.
fn safe(left: usize, right: usize, rows: usize) -> (usize, usize) {
    if !whole_packets(right - left, rows) { (left, right) } else if left > 0 { (left - 1, right) } else { (left, right + 1) }
}

/// The bar takes no picture any more: it has to be attached again.
#[derive(Debug)]
pub struct Stuck;
impl std::fmt::Display for Stuck {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str("the bar takes no picture any more")
    }
}
impl std::error::Error for Stuck {}

fn named<T: ResourceHandle>(card: &Card, handle: T, name: &str) -> Result<property::Handle> {
    for id in card.get_properties(handle)?.as_props_and_values().0 {
        if card.get_property(*id)?.name().to_str()? == name {
            return Ok(*id);
        }
    }
    Err(format!("the panel has no {name}").into())
}

impl Panel {
    pub fn new(card: File) -> Result<Self> {
        let card = Card(card);
        card.set_client_capability(ClientCapability::UniversalPlanes, true)?;
        card.set_client_capability(ClientCapability::Atomic, true)?;
        let all = card.resource_handles()?;
        let connector = all.connectors().iter().filter_map(|c| card.get_connector(*c, true).ok()).find(|c| c.state() == connector::State::Connected).ok_or("nothing is connected")?;
        let mode = *connector.modes().first().ok_or("no mode")?;
        let (across, along) = mode.size();
        if along / across.max(1) < 30 || across != crate::lay::HEIGHT as u16 {
            return Err(format!("a panel of {along} x {across} is no Touch Bar that is known").into());
        }
        let crtc = card.get_crtc(*all.crtcs().first().ok_or("no CRTC")?)?;
        let plane = *card.plane_handles()?.first().ok_or("no plane")?;
        let buffer = card.create_dumb_buffer((64, along.into()), DrmFourcc::Xrgb8888, 32)?;
        let framebuffer = card.add_framebuffer(&buffer, 24, 32)?;

        let mut ask = atomic::AtomicModeReq::new();
        ask.add_property(connector.handle(), named(&card, connector.handle(), "CRTC_ID")?, property::Value::CRTC(Some(crtc.handle())));
        ask.add_property(crtc.handle(), named(&card, crtc.handle(), "MODE_ID")?, card.create_property_blob(&mode)?);
        ask.add_property(crtc.handle(), named(&card, crtc.handle(), "ACTIVE")?, property::Value::Boolean(true));
        ask.add_property(plane, named(&card, plane, "FB_ID")?, property::Value::Framebuffer(Some(framebuffer)));
        ask.add_property(plane, named(&card, plane, "CRTC_ID")?, property::Value::CRTC(Some(crtc.handle())));
        for (name, value) in [("SRC_X", 0), ("SRC_Y", 0), ("SRC_W", u64::from(across) << 16), ("SRC_H", u64::from(along) << 16), ("CRTC_W", across.into()), ("CRTC_H", along.into())] {
            ask.add_property(plane, named(&card, plane, name)?, property::Value::UnsignedRange(value));
        }
        for name in ["CRTC_X", "CRTC_Y"] {
            ask.add_property(plane, named(&card, plane, name)?, property::Value::SignedRange(0));
        }
        card.atomic_commit(AtomicCommitFlags::ALLOW_MODESET, ask)?;
        let stride = card.get_framebuffer(framebuffer)?.pitch() as usize;
        Ok(Self { card, buffer, framebuffer, stride, width: along.into(), height: across.into() })
    }

    /// Sends the columns from `left` to `right`; the panel stands on its side.
    pub fn send(&mut self, pixels: &[u32], left: usize, right: usize, light: f32) -> Result<()> {
        let (left, right) = safe(left, right, self.height);
        let mut map = self.card.map_dumb_buffer(&mut self.buffer)?;
        let to = map.as_mut();
        let dim = (light.clamp(0.0, 1.0) * 256.0) as u32;
        for y in 0..self.height {
            for x in left..right {
                let p = pixels[y * self.width + x];
                let p = if dim >= 256 { p } else { ((p >> 16 & 255) * dim >> 8) << 16 | ((p >> 8 & 255) * dim >> 8) << 8 | ((p & 255) * dim >> 8) };
                let at = x * self.stride + (self.height - 1 - y) * 4;
                to[at..at + 4].copy_from_slice(&p.to_le_bytes());
            }
        }
        drop(map);
        let began = Instant::now();
        self.card.dirty_framebuffer(self.framebuffer, &[ClipRect::new(0, left as u16, self.height as u16, right as u16)])?;
        // A picture takes 5 ms. The driver tells nobody that it waited its whole second in vain.
        if began.elapsed() < Duration::from_millis(900) { Ok(()) } else { Err(Stuck.into()) }
    }
}

impl Drop for Panel {
    fn drop(&mut self) {
        let _ = self.card.destroy_framebuffer(self.framebuffer);
        let _ = self.card.destroy_dumb_buffer(self.buffer);
    }
}

// ---- its lamp: off, dim, bright ----

pub struct Lamp {
    file: File,
    now: Option<u32>,
}

pub fn light() -> Result<File> {
    let place = ["t2tb_backlight", "appletb_backlight"].iter().map(|n| Path::new("/sys/class/backlight").join(n).join("brightness")).find(|p| p.exists()).ok_or("no lamp")?;
    Ok(OpenOptions::new().write(true).open(place)?)
}

impl Lamp {
    pub fn new(file: File) -> Self {
        Self { file, now: None }
    }
    pub fn set(&mut self, value: u32) -> Result<()> {
        if self.now != Some(value) {
            self.file.seek(SeekFrom::Start(0))?;
            self.file.write_all(format!("{value}\n").as_bytes())?;
            self.now = Some(value);
        }
        Ok(())
    }
}

// ---- the click of the trackpad ----

const APART: Duration = Duration::from_millis(40);

pub struct Clicks {
    to: Option<Sender<(&'static [u8], Instant)>>,
    last: Instant,
    pressed: Instant,
}

pub fn clicks() -> Result<File> {
    Ok(OpenOptions::new().write(true).open("/sys/module/t2_trackpad_actuator/parameters/play")?)
}

impl Clicks {
    pub fn new(file: Option<File>) -> Self {
        let to = file.and_then(|mut file| {
            let (to, all) = mpsc::channel::<(&'static [u8], Instant)>();
            // It sleeps in the kernel until something is to be felt.
            thread::Builder::new().name("clicks".into()).stack_size(64 * 1024).spawn(move || {
                while let Ok((what, when)) = all.recv() {
                    thread::sleep(when.saturating_duration_since(Instant::now()));
                    let _ = file.seek(SeekFrom::Start(0)).and_then(|_| file.write_all(what));
                }
            }).ok()?;
            Some(to)
        });
        Self { to, last: Instant::now(), pressed: Instant::now() }
    }
    fn play(&mut self, what: &'static [u8], when: Instant) {
        if let Some(to) = &self.to {
            let _ = to.send((what, when));
        }
    }
    pub fn press(&mut self) {
        let now = Instant::now();
        self.pressed = now;
        if now - self.last >= APART {
            self.last = now;
            self.play(b"light\n", now);
        }
    }
    /// Never closer than 80 ms to the press, or the two are one.
    pub fn release(&mut self) {
        let when = (self.pressed + 2 * APART).max(Instant::now());
        self.play(b"firm\n", when);
    }
    pub fn stop(&mut self) {
        self.play(b"firm\n", Instant::now());
    }
}

// ---- evdev ----

fn io(kind: u64, number: u64, size: usize) -> libc::c_ulong {
    (kind << 30 | (size as u64) << 16 | 0x45 << 8 | number) as libc::c_ulong
}
fn write_io(number: u64, size: usize) -> libc::c_ulong {
    io(1, number, size)
}
fn read_io(number: u64, size: usize) -> libc::c_ulong {
    io(2, number, size)
}

/// The event node of the device with this name.
fn node(fits: impl Fn(&str) -> bool) -> Option<PathBuf> {
    fs::read_dir("/sys/class/input").ok()?.flatten().find_map(|entry| {
        let name = entry.file_name().into_string().ok()?;
        name.starts_with("event").then_some(())?;
        let said = fs::read_to_string(entry.path().join("device/name")).ok()?;
        fits(said.trim()).then(|| Path::new("/dev/input").join(name))
    })
}

pub struct Events {
    file: File,
}

#[derive(Clone, Copy, Debug)]
pub struct Raw {
    pub kind: u16,
    pub code: u16,
    pub value: i32,
}

const SIZE: usize = std::mem::size_of::<libc::input_event>();

impl Raw {
    /// As the kernel writes it, at no time.
    pub fn bytes(&self) -> [u8; SIZE] {
        let mut all = [0; SIZE];
        all[SIZE - 8..SIZE - 6].copy_from_slice(&self.kind.to_ne_bytes());
        all[SIZE - 6..SIZE - 4].copy_from_slice(&self.code.to_ne_bytes());
        all[SIZE - 4..].copy_from_slice(&self.value.to_ne_bytes());
        all
    }
}

/// A file that does not wait when there is nothing to read.
impl From<File> for Events {
    fn from(file: File) -> Self {
        Self { file }
    }
}

fn open_events(path: &Path) -> Result<File> {
    Ok(OpenOptions::new().read(true).custom_flags(libc::O_NONBLOCK).open(path)?)
}

impl Events {
    pub fn fd(&self) -> RawFd {
        self.file.as_raw_fd()
    }
    /// All that wait. An error means that the device is gone; what it said before comes first.
    pub fn read(&mut self) -> std::io::Result<Vec<Raw>> {
        let (mut all, mut bytes) = (vec![], [0u8; SIZE * 64]);
        loop {
            match self.file.read(&mut bytes) {
                Ok(0) if all.is_empty() => return Err(std::io::ErrorKind::UnexpectedEof.into()),
                Ok(0) => return Ok(all),
                Ok(count) => all.extend(bytes[..count].chunks_exact(SIZE).map(|e| {
                    let e = &e[SIZE - 8..];
                    Raw { kind: u16::from_ne_bytes([e[0], e[1]]), code: u16::from_ne_bytes([e[2], e[3]]), value: i32::from_ne_bytes([e[4], e[5], e[6], e[7]]) }
                })),
                Err(e) if e.kind() == std::io::ErrorKind::WouldBlock => return Ok(all),
                Err(e) if e.kind() == std::io::ErrorKind::Interrupted => {}
                Err(e) => return if all.is_empty() { Err(e) } else { Ok(all) },
            }
        }
    }
}

pub const FN: u16 = 0x1d0;
pub const COMMAND: [u16; 2] = [125, 126];

/// The keyboard, of which the kernel hands over fn and Command and no other key: this program never learns what is typed,
/// and does not wake for it.
pub fn modifiers() -> Result<Events> {
    let events = Events::from(open_events(&node(|n| n.contains("Apple Internal Keyboard / Trackpad") && !n.contains("virtual")).ok_or("no keyboard")?)?);
    #[repr(C)]
    struct Mask {
        kind: u32,
        size: u32,
        at: u64,
    }
    let mut keys = [0u8; 96];
    for key in [FN, COMMAND[0], COMMAND[1]] {
        keys[key as usize / 8] |= 1 << (key % 8);
    }
    let none = [0u8; 96];
    // Keys, and nothing of what else a keyboard says (moved, switches, scan codes, lights).
    for (kind, bits) in [(1u32, &keys), (2, &none), (3, &none), (4, &none), (5, &none), (0x11, &none)] {
        let mask = Mask { kind, size: bits.len() as u32, at: bits.as_ptr() as u64 };
        // SAFETY: EVIOCSMASK reads `size` bytes at `at`, which outlive the call.
        let said = unsafe { libc::ioctl(events.fd(), write_io(0x93, std::mem::size_of::<Mask>()), &mask) };
        if said < 0 && kind == 1 {
            return Err("the kernel cannot leave out the other keys".into());
        }
    }
    Ok(events)
}

/// A finger on the bar: from 0 to 1 along it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Touch {
    Down(u32, f32),
    Move(u32, f32),
    Up(u32),
}

pub struct Digitizer {
    pub events: Events,
    pub fingers: Fingers,
}

/// Protocol B of the kernel: each slot is a finger, a report ends with SYN.
pub struct Fingers {
    most: f32,
    slot: usize,
    slots: [Slot; 11],
}

#[derive(Clone, Copy, Default)]
struct Slot {
    here: bool,
    was: bool,
    x: i32,
    moved: bool,
}

impl Fingers {
    pub fn new(most: i32) -> Self {
        Self { most: most.max(1) as f32, slot: 0, slots: [Slot::default(); 11] }
    }
    pub fn read(&mut self, raw: &[Raw]) -> Vec<Touch> {
        let mut all = vec![];
        for e in raw {
            match (e.kind, e.code) {
                (3, 0x2f) => self.slot = (e.value.max(0) as usize).min(self.slots.len() - 1),
                (3, 0x39) => self.slots[self.slot].here = e.value >= 0,
                (3, 0x35) => {
                    self.slots[self.slot].x = e.value;
                    self.slots[self.slot].moved = true;
                }
                (0, 0) => {
                    for (i, s) in self.slots.iter_mut().enumerate() {
                        let x = s.x as f32 / self.most;
                        match (s.was, s.here) {
                            (false, true) => all.push(Touch::Down(i as u32, x)),
                            (true, false) => all.push(Touch::Up(i as u32)),
                            (true, true) if s.moved => all.push(Touch::Move(i as u32, x)),
                            _ => {}
                        }
                        (s.was, s.moved) = (s.here, false);
                    }
                }
                // Some were lost: nobody is there until the next touch.
                (0, 3) => self.slots.iter_mut().for_each(|s| s.here = false),
                _ => {}
            }
        }
        all
    }
}

pub fn touch() -> Result<File> {
    open_events(&node(|n| n.contains("Touch Bar Display")).ok_or("no digitizer")?)
}

pub fn digitizer(file: File) -> Result<Digitizer> {
    let events = Events::from(file);
    let mut range = [0i32; 6];
    // SAFETY: EVIOCGABS fills six integers.
    if unsafe { libc::ioctl(events.fd(), read_io(0x40 + 0x35, 24), &mut range) } < 0 {
        return Err(std::io::Error::last_os_error().into());
    }
    Ok(Digitizer { events, fingers: Fingers::new(range[2]) })
}

// ---- the keys that the bar has ----

pub struct Keys(File);

impl Keys {
    /// Esc, and F1 to F12.
    pub const HAS: [u16; 13] = [1, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 87, 88];

    pub fn open() -> Result<Self> {
        Self::new(OpenOptions::new().write(true).open("/dev/uinput")?)
    }
    pub fn new(file: File) -> Result<Self> {
        let call = |number: u64, value: libc::c_int| -> Result<()> {
            // SAFETY: UI_SET_EVBIT and UI_SET_KEYBIT take a number.
            let said = unsafe { libc::ioctl(file.as_raw_fd(), (1u64 << 30 | 4 << 16 | 0x55 << 8 | number) as libc::c_ulong, value) };
            if said < 0 { Err(std::io::Error::last_os_error().into()) } else { Ok(()) }
        };
        call(100, 1)?;
        for key in Self::HAS {
            call(101, key.into())?;
        }
        // struct uinput_setup: bus, maker, product, version, name, effects. The name is the one that the old program gave it.
        let mut setup = [0u8; 92];
        for (i, part) in [0x19u16, 0x1209, 0x4b32, 1].iter().enumerate() {
            setup[i * 2..i * 2 + 2].copy_from_slice(&part.to_ne_bytes());
        }
        setup[8..20].copy_from_slice(b"T2 Touch Bar");
        // SAFETY: UI_DEV_SETUP reads the 92 bytes, UI_DEV_CREATE takes nothing.
        unsafe {
            if libc::ioctl(file.as_raw_fd(), (1u64 << 30 | 92 << 16 | 0x55 << 8 | 3) as libc::c_ulong, setup.as_ptr()) < 0 || libc::ioctl(file.as_raw_fd(), (0x55 << 8 | 1) as libc::c_ulong) < 0 {
                return Err(std::io::Error::last_os_error().into());
            }
        }
        Ok(Self(file))
    }
    pub fn key(&mut self, key: u16, down: bool) {
        let all = [Raw { kind: 1, code: key, value: down.into() }, Raw { kind: 0, code: 0, value: 0 }];
        let _ = self.0.write_all(&all.map(|e| e.bytes()).concat());
    }
}

// ---- what the lamps of the Mac have now ----

/// Its folder, in /sys, and how bright it can be. For the screen: firmware before platform before raw, never the bar itself.
pub fn screen_lamp() -> Option<(String, u32)> {
    fs::read_dir("/sys/class/backlight").ok()?.flatten().filter_map(|e| {
        let name = e.file_name().into_string().ok()?;
        let kind = fs::read_to_string(e.path().join("type")).ok()?;
        let rank = ["firmware", "platform", "raw"].iter().position(|k| *k == kind.trim())?;
        (!name.contains("tb_backlight")).then(|| (rank, name))
    }).min().and_then(|(_, name)| lamp("backlight", name))
}
pub fn key_lamp() -> Option<(String, u32)> {
    let name = fs::read_dir("/sys/class/leds").ok()?.flatten().filter_map(|e| e.file_name().into_string().ok()).find(|n| n.ends_with("kbd_backlight"))?;
    lamp("leds", name)
}
fn lamp(kind: &str, name: String) -> Option<(String, u32)> {
    let most = number(kind, &name, "max_brightness")?;
    (most > 0).then_some((name, most))
}
pub fn number(kind: &str, name: &str, what: &str) -> Option<u32> {
    fs::read_to_string(Path::new("/sys/class").join(kind).join(name).join(what)).ok()?.trim().parse().ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn raw(all: &[(u16, u16, i32)]) -> Vec<Raw> {
        all.iter().map(|(kind, code, value)| Raw { kind: *kind, code: *code, value: *value }).collect()
    }

    #[test]
    fn no_picture_ends_with_an_empty_packet() {
        assert!(whole_packets(113, 60), "the one that stopped a real bar");
        for wide in [2008, 2170] {
            for left in 0..wide {
                for right in left + 1..=wide {
                    let (a, b) = safe(left, right, 60);
                    assert!(!whole_packets(b - a, 60) && a <= left && b >= right && b <= wide, "{left} to {right} of {wide}");
                }
            }
        }
    }

    #[test]
    fn fingers_come_move_and_go() {
        let mut f = Fingers::new(1000);
        assert_eq!(f.read(&raw(&[(3, 0x2f, 0), (3, 0x39, 7), (3, 0x35, 500), (0, 0, 0)])), [Touch::Down(0, 0.5)]);
        assert_eq!(f.read(&raw(&[(3, 0x35, 600), (3, 0x2f, 1), (3, 0x39, 8), (3, 0x35, 100), (0, 0, 0)])), [Touch::Move(0, 0.6), Touch::Down(1, 0.1)]);
        assert_eq!(f.read(&raw(&[(0, 0, 0)])), [], "nothing moved");
        assert_eq!(f.read(&raw(&[(3, 0x39, -1), (0, 0, 0)])), [Touch::Up(1)]);
        assert_eq!(f.read(&raw(&[(0, 3, 0), (0, 0, 0)])), [Touch::Up(0)], "events were lost: the finger is let go");
    }

    /// The numbers of linux/input.h and linux/uinput.h.
    #[test]
    fn calls_of_the_kernel() {
        assert_eq!(write_io(0x93, 16), 0x4010_4593); // EVIOCSMASK
        assert_eq!(read_io(0x75, 24), 0x8018_4575); // EVIOCGABS(ABS_MT_POSITION_X)
        assert_eq!(1u64 << 30 | 92 << 16 | 0x55 << 8 | 3, 0x405c_5503); // UI_DEV_SETUP
    }
}

/// A pipe in place of a device, for the tests.
pub fn pretend(path: &Path) -> Result<Events> {
    Ok(Events { file: OpenOptions::new().read(true).write(true).custom_flags(libc::O_NONBLOCK).open(path)? })
}
pub fn pretend_digitizer(path: &Path) -> Result<Digitizer> {
    Ok(Digitizer { events: pretend(path)?, fingers: Fingers::new(32767) })
}
