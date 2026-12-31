//! H.264 for an export, made by a program of the system: by the video part of the processor (VA-API) where there is one,
//! otherwise by x264, which has hand-written code for AVX2. Both are several times as fast as an encoder that is built in.
//!
//! The app renders the pictures from the originals, as always, and writes them raw into the program; the coded pictures come
//! back and the app puts them into its file. Which program that is and what it is told stands in [`command`] and nowhere
//! else. Nothing is sent anywhere, and no file is made.

use std::io::{Read, Write};
use std::path::Path;
use std::process::{Child, ChildStdin, Command, Stdio};
use std::sync::mpsc::{Receiver, channel};
use std::thread::JoinHandle;

/// The part of the graphics driver that computes without a screen.
const RENDER_NODE: &str = "/dev/dri/renderD128";

/// The program of dynOS for exports. It runs an encoder behind everything else, so that the desktop stays smooth.
const RENDER: &str = "/usr/local/bin/dynos-render";

/// What is encoded: 8 bits, 4:2:0, BT.709 in limited range, whole pictures with square pixels.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Job {
    pub width: u32,
    pub height: u32,
    /// Pictures a second, as a fraction.
    pub rate: (u32, u32),
    pub kbps: u32,
    pub max_kbps: u32,
    /// Constant bit rate.
    pub constant: bool,
    /// Pictures from one key frame to the next, at most.
    pub key_every: u32,
    /// High profile, otherwise Main.
    pub high: bool,
}

/// One coded picture. There are no B-frames: pictures come out in the order they went in.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Unit {
    /// Its parts, each after its length in four bytes, as MP4 keeps them.
    pub data: Vec<u8>,
    pub key: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Way {
    VaApi,
    X264,
}

/// The program for a job: raw 4:2:0 pictures on its standard input, an H.264 byte stream with a delimiter before every
/// picture on its standard output, no B-frames. To use another program, change it here. The bit rate is the one of the export's
/// settings, so nothing has to be looked for in samples; `behind` has dynOS's program for exports start it.
fn command(way: Way, job: &Job, behind: bool) -> Command {
    let mut to = Command::new(if behind { RENDER } else { "ffmpeg" });
    if behind {
        to.args(["--background", "ffmpeg"]);
    }
    let colours = "setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709";
    to.args(["-hide_banner", "-nostats", "-loglevel", "error"]);
    if way == Way::VaApi {
        to.args(["-vaapi_device", RENDER_NODE]);
    }
    to.args(["-f", "rawvideo", "-pixel_format", "yuv420p", "-video_size", &format!("{}x{}", job.width, job.height)]);
    to.args(["-framerate", &format!("{}/{}", job.rate.0, job.rate.1), "-i", "pipe:0", "-an", "-fps_mode", "passthrough"]);
    match way {
        Way::VaApi => {
            to.args(["-vf", &format!("{colours},format=nv12,hwupload"), "-c:v", "h264_vaapi"]);
            to.args(["-rc_mode", if job.constant { "CBR" } else { "VBR" }]);
        }
        Way::X264 => {
            to.args(["-vf", colours, "-c:v", "libx264", "-preset", "veryfast"]);
        }
    }
    let most = if job.constant { job.kbps } else { job.max_kbps.max(job.kbps) };
    to.args(["-profile:v", if job.high { "high" } else { "main" }, "-bf", "0", "-g", &job.key_every.to_string()]);
    to.args(["-b:v", &format!("{}k", job.kbps), "-maxrate", &format!("{most}k"), "-bufsize", &format!("{}k", u64::from(most) * 2)]);
    to.args(["-bsf:v", "h264_metadata=aud=insert", "-f", "h264", "pipe:1"]);
    to
}

/// A running encoder.
pub struct Stream {
    way: Way,
    /// Bytes of the three planes of a picture.
    planes: [usize; 3],
    child: Child,
    to: Option<ChildStdin>,
    from: Receiver<Vec<u8>>,
    reader: Option<JoinHandle<()>>,
    errors: Option<JoinHandle<String>>,
    cut: Cut,
    sets: Sets,
    sent: u64,
    done: u64,
}

impl Stream {
    /// The fastest way that works for this very job, or `None`: then the app's own encoder has to do it. Each way first
    /// encodes two grey pictures; that takes a moment, tells whether it works, and gives the parameter sets that a file
    /// needs before the first picture is ready.
    pub fn open(job: &Job) -> Option<Self> {
        let fits = job.width > 0 && job.height > 0 && job.width % 2 == 0 && job.height % 2 == 0 && job.rate.0 > 0 && job.rate.1 > 0;
        if !crate::here() || !fits {
            return None;
        }
        // Without dynOS's program, or when it does not work, the encoder is started all the same.
        let ways = [true, false].into_iter().flat_map(|behind| [(Way::VaApi, behind), (Way::X264, behind)]);
        let there = |(way, behind): &(Way, bool)| (*way != Way::VaApi || Path::new(RENDER_NODE).exists()) && (!behind || Path::new(RENDER).exists());
        ways.filter(there).find_map(|(way, behind)| {
            let started = tried(command(way, job, behind), job).and_then(|sets| Self::start(way, command(way, job, behind), job, sets));
            started.map_err(|why| eprintln!("{}: {why}", way.name())).ok()
        })
    }

    fn start(way: Way, mut command: Command, job: &Job, sets: Sets) -> Result<Self, String> {
        let mut child = command.stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().map_err(|e| e.to_string())?;
        let (to, out, err) = (child.stdin.take(), child.stdout.take(), child.stderr.take());
        let (give, from) = channel();
        // The program stops taking pictures while nobody takes what it has made, so that is done beside.
        let reader = std::thread::spawn(move || {
            let Some(mut out) = out else { return };
            let mut part = vec![0u8; 1 << 16];
            while let Ok(n) = out.read(&mut part) {
                if n == 0 || give.send(part[..n].to_vec()).is_err() {
                    return;
                }
            }
        });
        let errors = std::thread::spawn(move || {
            let mut said = Vec::new();
            if let Some(mut err) = err {
                // Enough to tell what is wrong; the rest is still taken, so that the program never waits.
                let _ = err.by_ref().take(4000).read_to_end(&mut said);
                let _ = std::io::copy(&mut err, &mut std::io::sink());
            }
            String::from_utf8_lossy(&said).trim().to_owned()
        });
        let luma = job.width as usize * job.height as usize;
        Ok(Self {
            way,
            planes: [luma, luma / 4, luma / 4],
            child,
            to,
            from,
            reader: Some(reader),
            errors: Some(errors),
            cut: Cut::default(),
            sets,
            sent: 0,
            done: 0,
        })
    }

    /// What does the work, for the report of the export.
    pub fn name(&self) -> &'static str {
        self.way.name()
    }

    /// The sequence and the picture parameter set.
    pub fn parameter_sets(&self) -> (&[u8], &[u8]) {
        (&self.sets.sequence, &self.sets.picture)
    }

    /// Gives it the next picture and takes what is ready by now, often nothing.
    pub fn push(&mut self, planes: [&[u8]; 3]) -> Result<Vec<Unit>, String> {
        if planes.map(<[u8]>::len) != self.planes {
            return Err("a picture of another size".into());
        }
        let Some(to) = self.to.as_mut() else { return Err("it has ended already".into()) };
        let wrote = planes.into_iter().try_for_each(|plane| to.write_all(plane));
        if let Err(e) = wrote {
            let said = self.stop();
            return Err(if said.is_empty() { e.to_string() } else { said });
        }
        self.sent += 1;
        let mut ready = Vec::new();
        while let Ok(part) = self.from.try_recv() {
            ready.extend(self.cut.feed(&part));
        }
        self.units(ready)
    }

    /// Says that there are no more pictures and takes the rest. Every picture that went in must have come out.
    pub fn finish(&mut self) -> Result<Vec<Unit>, String> {
        drop(self.to.take());
        let mut ready = Vec::new();
        // Ends when the program closes its output.
        while let Ok(part) = self.from.recv() {
            ready.extend(self.cut.feed(&part));
        }
        ready.push(self.cut.rest());
        let ended = self.child.wait().map_err(|e| e.to_string())?;
        if !ended.success() {
            let said = self.stop();
            return Err(if said.is_empty() { ended.to_string() } else { said });
        }
        let units = self.units(ready)?;
        if self.done != self.sent {
            return Err(format!("{} of {} pictures came back", self.done, self.sent));
        }
        Ok(units)
    }

    fn units(&mut self, pictures: Vec<Vec<u8>>) -> Result<Vec<Unit>, String> {
        let mut units = Vec::new();
        for bytes in pictures {
            units.extend(self.sets.unit(&bytes)?);
        }
        self.done += units.len() as u64;
        Ok(units)
    }

    /// Ends the program and returns what it said.
    fn stop(&mut self) -> String {
        drop(self.to.take());
        let _ = self.child.kill();
        let _ = self.child.wait();
        if let Some(reader) = self.reader.take() {
            let _ = reader.join();
        }
        self.errors.take().and_then(|errors| errors.join().ok()).unwrap_or_default()
    }
}

impl Drop for Stream {
    fn drop(&mut self) {
        self.stop();
    }
}

impl Way {
    fn name(self) -> &'static str {
        match self {
            Way::VaApi => "VA-API",
            Way::X264 => "x264",
        }
    }
}

/// Encodes two grey pictures and returns the parameter sets.
fn tried(command: Command, job: &Job) -> Result<Sets, String> {
    let mut trial = Stream::start(Way::X264, command, job, Sets::default())?;
    let [luma, chroma, _] = trial.planes.map(|bytes| vec![128u8; bytes]);
    for _ in 0..2 {
        trial.push([&luma, &chroma, &chroma])?;
    }
    trial.finish()?;
    let sets = std::mem::take(&mut trial.sets);
    // Shorter ones cannot be: a decoder's configuration quotes the first four bytes.
    if sets.sequence.len() < 4 || sets.picture.is_empty() { Err("no parameter sets".into()) } else { Ok(sets) }
}

/// Cuts the byte stream into pictures, at the delimiter before each.
#[derive(Default)]
struct Cut {
    bytes: Vec<u8>,
    /// No delimiter starts before this place, except the one at the very start.
    looked: usize,
}

impl Cut {
    fn feed(&mut self, more: &[u8]) -> Vec<Vec<u8>> {
        self.bytes.extend_from_slice(more);
        let mut whole = Vec::new();
        loop {
            let from = self.looked.max(1);
            let next = self.bytes.get(from..).and_then(|rest| rest.windows(4).position(|w| w[..3] == [0, 0, 1] && w[3] & 0x1f == 9));
            let Some(next) = next else { break };
            let rest = self.bytes.split_off(from + next);
            whole.push(std::mem::replace(&mut self.bytes, rest));
            self.looked = 1;
        }
        // Three bytes of a delimiter may be here already.
        self.looked = self.bytes.len().saturating_sub(3);
        whole
    }

    fn rest(&mut self) -> Vec<u8> {
        self.looked = 0;
        std::mem::take(&mut self.bytes)
    }
}

/// The parts of a piece of the byte stream, without their start codes.
fn parts(bytes: &[u8]) -> Vec<&[u8]> {
    let codes: Vec<usize> = bytes.windows(3).enumerate().filter(|(_, w)| **w == [0, 0, 1]).map(|(at, _)| at).collect();
    let mut found = Vec::with_capacity(codes.len());
    for (n, at) in codes.iter().enumerate() {
        let mut part = &bytes[at + 3..codes.get(n + 1).copied().unwrap_or(bytes.len())];
        // A part never ends in zero: these belong to the next start code.
        while let [before @ .., 0] = part {
            part = before;
        }
        if !part.is_empty() {
            found.push(part);
        }
    }
    found
}

/// The parameter sets of a stream. A file names them once, so they must not change.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
struct Sets {
    sequence: Vec<u8>,
    picture: Vec<u8>,
}

impl Sets {
    /// One picture as MP4 keeps it, or `None` for a piece without a picture.
    fn unit(&mut self, bytes: &[u8]) -> Result<Option<Unit>, String> {
        let mut unit = Unit { data: Vec::with_capacity(bytes.len() + 16), key: false };
        for part in parts(bytes) {
            let set = match part[0] & 0x1f {
                7 => &mut self.sequence,
                8 => &mut self.picture,
                9 => continue,
                kind => {
                    unit.key |= kind == 5;
                    let length = u32::try_from(part.len()).map_err(|e| e.to_string())?;
                    unit.data.extend_from_slice(&length.to_be_bytes());
                    unit.data.extend_from_slice(part);
                    continue;
                }
            };
            if set.is_empty() {
                *set = part.to_vec();
            } else if *set != part {
                return Err("the parameter sets changed on the way".into());
            }
        }
        Ok((!unit.data.is_empty()).then_some(unit))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const JOB: Job = Job { width: 64, height: 48, rate: (30_000, 1001), kbps: 2000, max_kbps: 3000, constant: false, key_every: 10, high: true };

    /// Three pictures: a key frame with its sets, and two more. The first start code is the long one.
    fn stream() -> Vec<u8> {
        let mut bytes = Vec::new();
        for part in [
            &[0u8, 0, 0, 1, 0x09, 0x10][..],
            &[0, 0, 0, 1, 0x67, 100, 0, 31, 7],
            &[0, 0, 0, 1, 0x68, 0xee, 60],
            &[0, 0, 1, 0x06, 5, 1, 0x80],
            &[0, 0, 1, 0x65, 1, 2, 3],
            &[0, 0, 0, 1, 0x09, 0x30],
            &[0, 0, 1, 0x41, 4, 0, 0, 3, 1],
            &[0, 0, 0, 1, 0x09, 0x30],
            &[0, 0, 1, 0x41, 5],
            &[0, 0, 1, 0x41, 6],
        ] {
            bytes.extend_from_slice(part);
        }
        bytes
    }

    #[test]
    fn a_stream_is_cut_into_pictures_wherever_the_reads_end() {
        let whole = stream();
        for size in 1..whole.len() {
            let (mut cut, mut sets, mut units) = (Cut::default(), Sets::default(), Vec::new());
            let mut pieces: Vec<Vec<u8>> = whole.chunks(size).flat_map(|part| cut.feed(part)).collect();
            pieces.push(cut.rest());
            for piece in pieces {
                units.extend(sets.unit(&piece).unwrap());
            }
            assert_eq!(sets, Sets { sequence: vec![0x67, 100, 0, 31, 7], picture: vec![0x68, 0xee, 60] }, "reads of {size}");
            assert_eq!(units.iter().map(|unit| unit.key).collect::<Vec<_>>(), [true, false, false], "reads of {size}");
            assert_eq!(units[0].data, [0, 0, 0, 4, 0x06, 5, 1, 0x80, 0, 0, 0, 4, 0x65, 1, 2, 3]);
            assert_eq!(units[1].data, [0, 0, 0, 6, 0x41, 4, 0, 0, 3, 1]);
            assert_eq!(units[2].data, [0, 0, 0, 2, 0x41, 5, 0, 0, 0, 2, 0x41, 6]);
        }
    }

    #[test]
    fn other_parameter_sets_in_the_middle_are_an_error() {
        let mut sets = Sets::default();
        sets.unit(&stream()).unwrap();
        assert!(sets.unit(&[0, 0, 1, 0x67, 1, 2, 3, 4]).is_err());
    }

    #[test]
    fn a_program_that_is_missing_or_fails_is_an_error_and_not_a_wait() {
        assert!(tried(Command::new("/no/such/program"), &JOB).is_err());
        let mut fails = Command::new("sh");
        fails.args(["-c", "echo no such encoder >&2; exit 3"]);
        let why = tried(fails, &JOB).unwrap_err();
        assert!(!why.is_empty());
        let mut silent = Command::new("sh");
        silent.args(["-c", "cat > /dev/null"]);
        assert!(tried(silent, &JOB).unwrap_err().contains("0 of 2"));
    }

    #[test]
    fn no_job_takes_b_frames_and_every_job_names_the_colours() {
        for way in [Way::VaApi, Way::X264] {
            let to = command(way, &JOB, false);
            let said: Vec<_> = to.get_args().map(|part| part.to_string_lossy().into_owned()).collect();
            assert!(said.windows(2).any(|pair| pair == ["-bf", "0"]) && said.windows(2).any(|pair| pair == ["-g", "10"]), "{said:?}");
            assert!(said.iter().any(|part| part.contains("colorspace=bt709")), "{said:?}");
        }
    }

    #[test]
    fn behind_everything_else_it_is_the_same_encoder() {
        let said = |behind| {
            let to = command(Way::X264, &JOB, behind);
            std::iter::once(to.get_program()).chain(to.get_args()).map(|part| part.to_string_lossy().into_owned()).collect::<Vec<_>>()
        };
        assert_eq!(said(true)[..2], [RENDER, "--background"]);
        assert_eq!(said(true)[2..], said(false));
    }

    /// With x264, which every machine with ffmpeg has: each picture comes back, the first and every tenth as a key frame.
    #[test]
    fn x264_gives_every_picture_back() {
        let ready = Command::new("ffmpeg").arg("-version").stdout(Stdio::null()).stderr(Stdio::null()).status();
        if !ready.is_ok_and(|status| status.success()) {
            eprintln!("skipped: no ffmpeg");
            return;
        }
        let sets = tried(command(Way::X264, &JOB, false), &JOB).unwrap();
        let mut stream = Stream::start(Way::X264, command(Way::X264, &JOB, false), &JOB, sets).unwrap();
        let mut units = Vec::new();
        for n in 0..25u8 {
            let luma: Vec<u8> = (0..64 * 48).map(|at| (at as u8).wrapping_mul(3).wrapping_add(n * 5)).collect();
            units.extend(stream.push([&luma, &[128; 32 * 24], &[128; 32 * 24]]).unwrap());
        }
        units.extend(stream.finish().unwrap());
        assert_eq!(units.len(), 25);
        assert!(units[0].key && units[10].key && !units[1].key);
        assert!(stream.push([&[0; 64 * 48], &[0; 32 * 24], &[0; 32 * 24]]).is_err(), "it has ended");
    }
}
