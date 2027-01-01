//! Pictures of the bar without the bar: every row at its real size, drawn by the same code (`dynos-touchbar --sheet FILE.ppm`).

use std::io::Write;

use crate::{
    lay::{HEIGHT, width},
    paint::{Colour, Frame, Signs, TEXT},
    scene::{Act, Face, Files, Level, LevelPage, Media, Own, Page, Timer, World, compose},
    stage::{Deed, Stage},
};

pub fn own() -> Vec<Own> {
    let one = |sign: &str, act| Own { face: Face { sign: sign.into(), words: String::new() }, act };
    vec![one("sun", Act::Slide(Level::Light)), one("volume-2", Act::Slide(Level::Sound)), one("dynio", Act::Run("dynio listen".into()))]
}

fn own_emoji() -> Vec<Own> {
    let mut all = own();
    all.insert(0, Own { face: Face { sign: "emoji".into(), words: String::new() }, act: Act::Page(Page::Emoji) });
    all
}

type Touch = Option<(f32, f32)>;

fn states(signs: &mut Signs) -> Vec<(&'static str, World, Touch)> {
    let emoji: std::rc::Rc<_> = signs.pictures().map(|p| p.row(&["❤️", "😂", "👍", "🎉"])).unwrap_or_default().into();
    let base = World { light: 0.62, sound: 0.44, keys: 0.3, own: own(), now: 1000.0, ..World::default() };
    let song = Media { title: "Clair de Lune".into(), artist: "Claude Debussy".into(), length: 301.0, place: 118.0, since: 1000.0, playing: true, seeks: true, next: true, previous: true };
    let app = |class: &str, title: &str| World { class: class.into(), title: title.into(), ..base.clone() };
    let timer = Timer { whole: 1500.0, ends: 1000.0 + 763.0, left: 0.0, runs: true, rings: false };
    vec![
        ("Desktop: nothing is open", base.clone(), None),
        ("An app that has no row of its own: calm", app("org.example.App", "App"), None),
        ("Browser, one tab: the page is the address field", app("firefox", "Touch Bar - Wikipedia — Mozilla Firefox"), None),
        ("Browser, several tabs: slide along them", World { tabs: ["Touch Bar - Wikipedia", "Inbox", "Golden ratio", "Lucide Icons"].map(String::from).to_vec(), tab: 2, ..app("firefox", "Golden ratio") }, None),
        ("Text is being written, in any app", World { writes: true, ..app("firefox", "Compose") }, None),
        ("Documents, slides and tables", app("org.dynos-crafts.Theorem", "Letter.docx"), Some((1004.0, 1004.0))),
        ("Files: something is selected", World { files: Some(Files { count: 1, name: "Invoice December.pdf".into() }), ..app("org.dynos.Vault", "Documents") }, None),
        ("Files: the finger is on Move to Trash", World { files: Some(Files { count: 3, name: String::new() }), ..app("org.dynos.Vault", "Documents") }, Some((1604.0, 1604.0))),
        ("Terminal", app("org.dynos.Quantum", "~/Projects — zsh"), None),
        ("Pictures and PDF", app("org.dynos.Prism", "Harbour at night.jpg"), None),
        ("Music in the background: a sign beside the strip", World { media: Some(song.clone()), ..app("firefox", "Touch Bar - Wikipedia — Mozilla Firefox") }, None),
        ("... touched, or nothing else to show: the player", World { media: Some(song.clone()), page: Page::Media, ..app("firefox", "") }, None),
        ("... a finger on the line: it grows, and follows 1:1", World { media: Some(song.clone()), page: Page::Media, ..app("firefox", "") }, Some((1210.0, 1330.0))),
        ("A timer runs", World { timer: Some(timer.clone()), ..app("org.dynos-crafts.Theorem", "Letter.docx") }, None),
        ("... touched", World { timer: Some(timer.clone()), page: Page::Timer, ..app("org.dynos-crafts.Theorem", "Letter.docx") }, None),
        ("... time is up", World { timer: Some(Timer { rings: true, ..timer }), ..base.clone() }, None),
        ("Brightness: touch the sun and slide in one go", World { page: Page::Slide(LevelPage(Level::Light)), ..app("firefox", "") }, Some((1758.0, 1640.0))),
        ("Volume (also: two fingers anywhere on the bar)", World { page: Page::Slide(LevelPage(Level::Sound)), ..app("firefox", "") }, None),
        ("Everything else: the last button of the strip", World { page: Page::More, quiet: true, ..app("firefox", "") }, None),
        ("Emoji: the ones used last, then all", World { page: Page::Emoji, emoji: emoji.clone(), own: own_emoji(), ..app("firefox", "") }, None),
        ("... moved by a finger", World { page: Page::Emoji, emoji, own: own_emoji(), ..app("firefox", "") }, Some((1150.0, 500.0))),
        ("Taking a picture of the screen", World { capture: Some("photo-area".into()), ..base.clone() }, None),
        ("Mission Control: the desktops", World { mission: true, desktops: vec![(1, "Firefox".into()), (2, "Theorem".into()), (3, "Desktop 3".into())], desktop: 2, ..base.clone() }, None),
        ("fn is held", World { fn_down: true, ..app("firefox", "") }, None),
        ("Command is held: the names and shortcuts of the same buttons", World { command: true, ..app("firefox", "Touch Bar - Wikipedia") }, None),
        ("Touch ID: the arrow points at the sensor", World { touch_id: "waiting".into(), ..base.clone() }, None),
        ("Locked: no word about what is open", World { locked: true, media: Some(song), ..app("firefox", "Secret") }, None),
    ]
}

/// One row as it is after everything has come to rest, with a finger from the first place to the second.
pub fn picture(world: &World, touch: Touch, signs: &mut Signs) -> Frame {
    let (mut stage, mut frame) = (Stage::new(), Frame::new(width() as usize, HEIGHT as usize));
    let mut world = world.clone();
    stage.show(&compose(&world), 0.0, signs);
    stage.settle();
    if let Some((from, to)) = touch {
        let opened = if let Page::Slide(LevelPage(level)) = world.page { Some(level) } else { None };
        stage.down(1, from, 1.0, signs);
        if let Some(level) = opened {
            stage.take(level, 1.0, signs);
        }
        for step in 1..=20 {
            for deed in stage.moved(1, from + (to - from) * step as f32 / 20.0, 1.0 + step as f64 * 0.016) {
                match deed {
                    Deed::Set(Level::Light, v) => world.light = v,
                    Deed::Set(Level::Sound, v) => world.sound = v,
                    _ => {}
                }
            }
        }
        stage.show(&compose(&world), 1.4, signs);
    }
    stage.draw(&mut frame, 9.0, signs);
    frame
}

pub fn write(path: &str, signs: &mut Signs) -> std::io::Result<()> {
    const SIDE: usize = 48;
    const ROW: usize = 128;
    let states = states(signs);
    let (width, height) = (width() as usize + 2 * SIDE, states.len() * ROW + SIDE + 16);
    let mut sheet = Frame::new(width, height);
    sheet.pixels.fill(0x1c1c1f);
    for (i, (name, world, touch)) in states.iter().enumerate() {
        let top = SIDE / 2 + i * ROW;
        let words = signs.text(name, 26.0, None, false);
        sheet.put(&words, SIDE as f32 + 4.0, top as f32 + 32.0, TEXT, 0.62, (0.0, width as f32));
        let frame = picture(world, *touch, signs);
        for y in 0..frame.height {
            let to = (top + 48 + y) * width + SIDE;
            sheet.pixels[to..to + frame.width].copy_from_slice(&frame.pixels[y * frame.width..(y + 1) * frame.width]);
        }
        if let Some((_, x)) = touch {
            finger(&mut sheet, SIDE as f32 + x, (top + 48 + 34) as f32);
        }
    }
    let mut out = std::io::BufWriter::new(std::fs::File::create(path)?);
    write!(out, "P6 {width} {height} 255\n")?;
    for p in &sheet.pixels {
        out.write_all(&[(p >> 16) as u8, (p >> 8) as u8, *p as u8])?;
    }
    Ok(())
}

/// Where the finger is: only on the sheet.
fn finger(sheet: &mut Frame, x: f32, y: f32) {
    const HERE: Colour = [0xff, 0xb3, 0x40];
    for py in (y as usize - 40)..(y as usize + 40) {
        for px in (x as usize - 40)..(x as usize + 40).min(sheet.width) {
            let d = ((px as f32 + 0.5 - x).powi(2) + (py as f32 + 0.5 - y).powi(2)).sqrt();
            let a = (1.5 - (d - 36.0).abs()).clamp(0.0, 1.0);
            if a > 0.0 && py < sheet.height {
                let old = sheet.pixels[py * sheet.width + px];
                let mix = |s: u32, c: u8| ((((old >> s) & 255) as f32 * (1.0 - a) + f32::from(c) * a) as u32) << s;
                sheet.pixels[py * sheet.width + px] = mix(16, HERE[0]) | mix(8, HERE[1]) | mix(0, HERE[2]);
            }
        }
    }
}
