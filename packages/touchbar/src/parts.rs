//! Who may have what of the Mac. The keyboard is a secret of the person who types: no program of theirs may read it, and this one
//! draws pictures, listens to players and runs as them. So the devices belong to a group that nobody is in, and a service of the
//! system opens them (`dynos-touchbar --parts`, started for each bar by dynos-touchbar-parts.socket). It hands over the panel, the
//! digitizer, the lamp and the clicks; of the keyboard it only says when fn or Command goes down or up, and of all keys that there
//! are it presses those of the bar. It stays as long as the bar does.
//!
//! Where that service is missing the program opens everything itself, as long as it may.

use std::{
    fs::{self, File},
    io::{Error, ErrorKind, Write},
    os::fd::{AsRawFd, FromRawFd, OwnedFd, RawFd},
    path::Path,
};

use crate::device::{self, COMMAND, Events, FN, Keys, Result};

const DOOR: &str = "/run/dynos-touchbar";

/// What the bar is made of. Without clicks and fn it is still a bar.
pub struct Parts {
    pub card: File,
    pub touch: File,
    pub lamp: File,
    pub clicks: Option<File>,
    pub modifiers: Option<Events>,
    pub keys: Hands,
}

/// Who presses the keys of the bar.
pub enum Hands {
    Own(Keys),
    Service(Line),
}

impl Hands {
    pub fn key(&mut self, key: u16, down: bool) {
        match self {
            Hands::Own(keys) => keys.key(key, down),
            Hands::Service(line) => {
                let [a, b] = key.to_ne_bytes();
                let _ = line.give(&[a, b, u8::from(down)], None);
            }
        }
    }
}

/// A socket that keeps messages apart; with each one a file can go along.
pub struct Line(OwnedFd);

fn ok(said: isize) -> std::io::Result<usize> {
    usize::try_from(said).map_err(|_| Error::last_os_error())
}

#[repr(C, align(8))]
struct Side([u8; 64]);

impl Line {
    fn knock(door: &str) -> std::io::Result<Self> {
        // SAFETY: plain numbers; the address is filled in below and its size is that of the structure.
        unsafe {
            let fd = ok(libc::socket(libc::AF_UNIX, libc::SOCK_SEQPACKET | libc::SOCK_CLOEXEC, 0) as isize)? as RawFd;
            let line = Self(OwnedFd::from_raw_fd(fd));
            let mut at: libc::sockaddr_un = std::mem::zeroed();
            at.sun_family = libc::AF_UNIX as _;
            for (to, from) in at.sun_path.iter_mut().zip(door.bytes().take(100)) {
                *to = from as _;
            }
            ok(libc::connect(fd, (&raw const at).cast(), std::mem::size_of_val(&at) as _) as isize)?;
            // Whatever the service does, the bar does not wait for it for ever.
            let most = libc::timeval { tv_sec: 3, tv_usec: 0 };
            ok(libc::setsockopt(fd, libc::SOL_SOCKET, libc::SO_RCVTIMEO, (&raw const most).cast(), std::mem::size_of_val(&most) as _) as isize)?;
            Ok(line)
        }
    }

    fn give(&self, words: &[u8], file: Option<RawFd>) -> std::io::Result<()> {
        let mut side = Side([0; 64]);
        let mut part = libc::iovec { iov_base: words.as_ptr().cast_mut().cast(), iov_len: words.len() };
        // SAFETY: everything the message points at lives through the call, and `side` has room for one file.
        unsafe {
            let mut all: libc::msghdr = std::mem::zeroed();
            (all.msg_iov, all.msg_iovlen) = (&mut part, 1);
            if let Some(file) = file {
                (all.msg_control, all.msg_controllen) = (side.0.as_mut_ptr().cast(), libc::CMSG_SPACE(4) as _);
                let head = libc::CMSG_FIRSTHDR(&all);
                ((*head).cmsg_level, (*head).cmsg_type, (*head).cmsg_len) = (libc::SOL_SOCKET, libc::SCM_RIGHTS, libc::CMSG_LEN(4) as _);
                libc::CMSG_DATA(head).cast::<RawFd>().write_unaligned(file);
            }
            ok(libc::sendmsg(self.0.as_raw_fd(), &all, libc::MSG_NOSIGNAL | libc::MSG_DONTWAIT))?;
        }
        Ok(())
    }

    /// The next message. Nothing in it: the other side is gone.
    fn take(&self) -> std::io::Result<(Vec<u8>, Option<File>)> {
        let (mut words, mut side) = ([0u8; 256], Side([0; 64]));
        let mut part = libc::iovec { iov_base: words.as_mut_ptr().cast(), iov_len: words.len() };
        // SAFETY: as above; a file that came is owned from here on, and only one fits.
        unsafe {
            let mut all: libc::msghdr = std::mem::zeroed();
            (all.msg_iov, all.msg_iovlen) = (&mut part, 1);
            (all.msg_control, all.msg_controllen) = (side.0.as_mut_ptr().cast(), libc::CMSG_SPACE(4) as _);
            let size = ok(libc::recvmsg(self.0.as_raw_fd(), &mut all, libc::MSG_CMSG_CLOEXEC))?;
            let head = libc::CMSG_FIRSTHDR(&all);
            let file = (!head.is_null() && (*head).cmsg_level == libc::SOL_SOCKET && (*head).cmsg_type == libc::SCM_RIGHTS && (*head).cmsg_len as usize >= libc::CMSG_LEN(4) as usize)
                .then(|| File::from_raw_fd(libc::CMSG_DATA(head).cast::<RawFd>().read_unaligned()));
            Ok((words[..size].to_vec(), file))
        }
    }

    /// The account at the other end.
    fn who(&self) -> std::io::Result<u32> {
        let mut who = libc::ucred { pid: 0, uid: u32::MAX, gid: u32::MAX };
        let mut size = std::mem::size_of_val(&who) as libc::socklen_t;
        // SAFETY: the kernel fills in at most `size` bytes.
        ok(unsafe { libc::getsockopt(self.0.as_raw_fd(), libc::SOL_SOCKET, libc::SO_PEERCRED, (&raw mut who).cast(), &mut size) } as isize)?;
        Ok(who.uid)
    }
}

// ---- the bar

pub fn take() -> Result<Parts> {
    match Line::knock(DOOR) {
        Ok(line) => gather(line),
        Err(error) if matches!(error.kind(), ErrorKind::NotFound | ErrorKind::ConnectionRefused) => Ok(Parts {
            card: device::card()?, touch: device::touch()?, lamp: device::light()?, clicks: device::clicks().ok(),
            modifiers: device::modifiers().inspect_err(|e| eprintln!("dynos-touchbar: fn: {e}")).ok(), keys: Hands::Own(Keys::open()?),
        }),
        Err(error) => Err(error.into()),
    }
}

fn gather(line: Line) -> Result<Parts> {
    let (mut card, mut touch, mut lamp, mut clicks, mut modifiers) = (None, None, None, None, None);
    loop {
        let (words, file) = line.take()?;
        match words.first() {
            Some(b'p') => card = file,
            Some(b't') => touch = file,
            Some(b'l') => lamp = file,
            Some(b'c') => clicks = file,
            Some(b'f') => modifiers = file.map(Events::from),
            Some(b'.') => break,
            Some(b'!') => return Err(String::from_utf8_lossy(&words[1..]).into()),
            _ => return Err("the service of the Touch Bar hung up".into()),
        }
    }
    Ok(Parts { card: card.ok_or("no panel came")?, touch: touch.ok_or("no digitizer came")?, lamp: lamp.ok_or("no lamp came")?, clicks, modifiers, keys: Hands::Service(line) })
}

// ---- the service of the system

/// The devices go to whoever sits in front of the Mac, and to no other account.
fn sits_here(uid: u32, seat: &str) -> bool {
    uid >= 1000 && seat.lines().any(|line| line.strip_prefix("ACTIVE_UID=").and_then(|n| n.parse().ok()) == Some(uid))
}

/// fn and Command, down and up. Whatever else a keyboard says ends here.
fn may_know(e: &device::Raw) -> bool {
    e.kind == 1 && (e.value == 0 || e.value == 1) && (e.code == FN || COMMAND.contains(&e.code))
}

/// The socket is the standard input.
pub fn serve() -> Result<()> {
    // SAFETY: systemd put the connection there, and nothing else here uses it.
    let line = Line(unsafe { OwnedFd::from_raw_fd(0) });
    let done = sits_here(line.who()?, &fs::read_to_string(Path::new("/run/systemd/seats/seat0")).unwrap_or_default()).then_some(()).ok_or_else(|| "this account is not in front of the Mac".into()).and_then(|()| hand_over(&line));
    let (mut keys, mut keyboard) = match done {
        Ok(rest) => rest,
        Err(error) => {
            let _ = line.give(format!("!{error}").as_bytes(), None);
            return Err(error);
        }
    };
    line.give(b".", None)?;
    attend(&line, keyboard.as_mut(), |key, down| keys.key(key, down))
}

type Keyboard = (Events, File);

fn hand_over(line: &Line) -> Result<(Keys, Option<Keyboard>)> {
    // Each of them is only kept by the bar from here on.
    line.give(b"p", Some(device::card()?.as_raw_fd()))?;
    line.give(b"t", Some(device::touch()?.as_raw_fd()))?;
    line.give(b"l", Some(device::light()?.as_raw_fd()))?;
    if let Ok(clicks) = device::clicks() {
        line.give(b"c", Some(clicks.as_raw_fd()))?;
    }
    let keyboard = match device::modifiers() {
        Ok(events) => {
            let (from, to) = pipe()?;
            line.give(b"f", Some(from.as_raw_fd()))?;
            Some((events, to))
        }
        Err(error) => {
            eprintln!("fn: {error}");
            None
        }
    };
    // systemd opens that one (OpenFile= in the unit): where Steam is installed, its rule takes it from the group and gives it to the
    // person, for the controllers that Steam makes up.
    let keys = match given("keys", &std::env::var("LISTEN_FDNAMES").unwrap_or_default()) {
        // SAFETY: systemd put it there for this program, and nothing else here uses it.
        Some(fd) => Keys::new(unsafe { File::from_raw_fd(fd) })?,
        None => Keys::open()?,
    };
    Ok((keys, keyboard))
}

/// The files that systemd hands over begin at 3, in the order of their names.
fn given(name: &str, names: &str) -> Option<RawFd> {
    names.split(':').position(|n| n == name).map(|at| at as RawFd + 3)
}

fn pipe() -> std::io::Result<(File, File)> {
    let mut ends = [0; 2];
    // SAFETY: two new files, which are owned from here on.
    unsafe {
        ok(libc::pipe2(ends.as_mut_ptr(), libc::O_CLOEXEC | libc::O_NONBLOCK) as isize)?;
        Ok((File::from_raw_fd(ends[0]), File::from_raw_fd(ends[1])))
    }
}

/// Until the bar is gone, or the keyboard: after sleep it is a new one, and the bar starts anew.
fn attend(line: &Line, mut keyboard: Option<&mut Keyboard>, mut press: impl FnMut(u16, bool)) -> Result<()> {
    loop {
        let of = |fd: RawFd| libc::pollfd { fd, events: libc::POLLIN, revents: 0 };
        let mut all = [of(line.0.as_raw_fd()), of(keyboard.as_ref().map_or(-1, |k| k.0.fd()))];
        // SAFETY: the array lives through the call.
        if unsafe { libc::poll(all.as_mut_ptr(), 2, -1) } < 0 {
            match Error::last_os_error() {
                error if error.kind() == ErrorKind::Interrupted => continue,
                error => return Err(error.into()),
            }
        }
        if all[1].revents != 0 && let Some((events, to)) = keyboard.as_mut() {
            for e in events.read()?.iter().filter(|e| may_know(e)) {
                // A bar that does not read loses it; this never waits.
                let _ = to.write_all(&e.bytes());
            }
        }
        if all[0].revents != 0 {
            match line.take()?.0.as_slice() {
                [] => return Ok(()),
                [a, b, down @ (0 | 1)] if Keys::HAS.contains(&u16::from_ne_bytes([*a, *b])) => press(u16::from_ne_bytes([*a, *b]), *down == 1),
                _ => return Err("the bar asked for something that it may not have".into()),
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::device::Raw;
    use std::io::Read;

    fn pair() -> (Line, Line) {
        let mut ends = [0; 2];
        // SAFETY: two new sockets, which are owned from here on.
        unsafe {
            assert_eq!(libc::socketpair(libc::AF_UNIX, libc::SOCK_SEQPACKET | libc::SOCK_CLOEXEC, 0, ends.as_mut_ptr()), 0);
            (Line(OwnedFd::from_raw_fd(ends[0])), Line(OwnedFd::from_raw_fd(ends[1])))
        }
    }

    #[test]
    fn files_go_along_and_arrive_as_what_they_are() {
        let (service, bar) = pair();
        for letter in [b"p", b"t", b"l", b"f"] {
            let (from, mut to) = pipe().unwrap();
            to.write_all(letter).unwrap();
            service.give(letter, Some(from.as_raw_fd())).unwrap();
        }
        service.give(b".", None).unwrap();
        let mut parts = gather(bar).unwrap();
        for (file, letter) in [(&mut parts.card, b'p'), (&mut parts.touch, b't'), (&mut parts.lamp, b'l')] {
            let mut one = [0];
            file.read_exact(&mut one).unwrap();
            assert_eq!(one[0], letter);
        }
        assert!(parts.clicks.is_none() && parts.modifiers.is_some());
        parts.keys.key(59, true);
        assert_eq!(service.take().unwrap().0, [59, 0, 1]);
        drop(parts);
        assert!(service.take().unwrap().0.is_empty(), "the bar is gone");
    }

    #[test]
    fn what_is_wrong_is_said_in_words() {
        let (service, bar) = pair();
        service.give("!no panel".as_bytes(), None).unwrap();
        assert_eq!(gather(bar).err().unwrap().to_string(), "no panel");
        let (service, bar) = pair();
        drop(service);
        assert!(gather(bar).is_err());
        let (service, bar) = pair();
        service.give(b"p", None).unwrap();
        service.give(b".", None).unwrap();
        assert!(gather(bar).is_err(), "a letter without its file");
    }

    #[test]
    fn of_the_keyboard_only_fn_and_command_get_through() {
        let (service, bar) = pair();
        let (from, mut typed) = pipe().unwrap();
        let (heard, to) = pipe().unwrap();
        let all: Vec<Raw> = (0..768u16).flat_map(|code| [1, 2, 0].map(|value| Raw { kind: 1, code, value })).chain((0..32).filter(|k| *k != 1).map(|kind| Raw { kind, code: FN, value: 1 })).collect();
        let sender = std::thread::spawn(move || {
            for e in &all {
                while typed.write_all(&e.bytes()).is_err() {
                    std::thread::sleep(std::time::Duration::from_millis(1));
                }
            }
        });
        let done = std::thread::spawn(move || {
            let mut keyboard = (Events::from(from), to);
            attend(&service, Some(&mut keyboard), |_, _| panic!("nobody asked for a key")).unwrap_err().to_string()
        });
        sender.join().unwrap();
        done.join().unwrap(); // the keyboard is gone
        let mut heard = Events::from(heard);
        let mut got = vec![];
        loop {
            match heard.read() {
                Ok(some) if some.is_empty() => break,
                Ok(some) => got.extend(some),
                Err(_) => break,
            }
        }
        drop(bar);
        assert_eq!(got.iter().map(|e| (e.code, e.value)).collect::<Vec<_>>(), [(125, 1), (125, 0), (126, 1), (126, 0), (FN, 1), (FN, 0)]);
    }

    #[test]
    fn only_the_keys_of_the_bar_are_pressed() {
        let mut pressed = vec![];
        let (service, bar) = pair();
        for key in Keys::HAS {
            bar.give(&[key.to_ne_bytes()[0], key.to_ne_bytes()[1], 1], None).unwrap();
        }
        drop(bar);
        attend(&service, None, |key, down| pressed.push((key, down))).unwrap();
        assert_eq!(pressed, Keys::HAS.map(|key| (key, true)));
        for wrong in [&[30, 0, 1][..], &[28, 0, 0], &[59, 1, 1], &[59, 0, 2], &[59, 0], &[59, 0, 1, 1], &[0; 200]] {
            let (service, bar) = pair();
            bar.give(wrong, None).unwrap();
            assert!(attend(&service, None, |key, _| panic!("{key} was pressed")).is_err(), "{wrong:?}");
        }
    }

    #[test]
    fn files_of_systemd() {
        assert_eq!(given("keys", "connection:keys"), Some(4));
        assert_eq!(given("keys", "keys"), Some(3));
        assert_eq!(given("keys", ""), None);
        assert_eq!(given("keys", "connection"), None);
    }

    #[test]
    fn only_who_sits_here() {
        let seat = "# This is private data. Do not parse.\nIS_SEAT0=1\nACTIVE=2\nACTIVE_UID=1000\nSESSIONS=2 c1\nUIDS=1000 1001\n";
        assert!(sits_here(1000, seat));
        assert!(!sits_here(1001, seat) && !sits_here(1000, "") && !sits_here(0, "ACTIVE_UID=0\n") && !sits_here(100, seat) && !sits_here(1000, "ACTIVE_UID=10001\n"));
        let (one, _other) = pair();
        // SAFETY: it only says who runs this.
        assert_eq!(one.who().unwrap(), unsafe { libc::getuid() });
    }
}
