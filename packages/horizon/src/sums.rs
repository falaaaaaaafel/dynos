//! Sums, as one would type them: 12 × (3 + 4), 20% of 350, 200 + 10%, sqrt 2, 5!, 0xff, 255 in hex.

pub struct Sum { pub value: f64 }

struct Reader<'a> { s: &'a [u8], at: usize, deep: u32, signs: u32 }

fn number(text: &str) -> Option<f64> {
    let (dots, commas) = (text.matches('.').count(), text.matches(',').count());
    let clean = match (dots, commas) {
        (_, 0) if dots <= 1 => text.to_string(),
        (0, _) if text.split(',').skip(1).all(|p| p.len() == 3) && !text.starts_with("0,") => text.replace(',', ""), // 1,234
        (0, 1) => text.replace(',', "."),                                                                          // 1,5
        (_, 0) => text.replace('.', ""),                                                                           // 1.000.000
        _ if text.rfind(',') > text.rfind('.') => text.replace('.', "").replace(',', "."),
        _ => text.replace(',', ""),
    };
    clean.parse().ok()
}

impl Reader<'_> {
    fn skip(&mut self) { while self.s.get(self.at) == Some(&b' ') { self.at += 1 } }
    fn peek(&mut self) -> Option<u8> { self.skip(); self.s.get(self.at).copied() }
    fn eat(&mut self, c: u8) -> bool { let yes = self.peek() == Some(c); if yes { self.at += 1 } yes }
    fn word(&mut self) -> String {
        self.skip();
        let from = self.at;
        while self.s.get(self.at).is_some_and(u8::is_ascii_alphabetic) { self.at += 1 }
        String::from_utf8_lossy(&self.s[from..self.at]).into_owned()
    }
    fn sum(&mut self) -> Option<f64> {
        let mut left = self.product()?.0;
        loop {
            let sign = match self.peek() { Some(c @ (b'+' | b'-')) => c, _ => return Some(left) };
            self.at += 1;
            self.signs += 1;
            let (mut right, percent) = self.product()?;
            if percent { right *= left } // 200 + 10%
            left = if sign == b'+' { left + right } else { left - right };
        }
    }
    /// The value, and whether it is nothing but a percentage.
    fn product(&mut self) -> Option<(f64, bool)> {
        let (mut left, mut percent) = self.sign()?;
        loop {
            match self.peek() {
                Some(b'*') => { self.at += 1; self.signs += 1; left *= self.sign()?.0 }
                Some(b'/') => { self.at += 1; self.signs += 1; let by = self.sign()?.0; if by == 0.0 { return None } left /= by }
                Some(b'(') => { self.signs += 1; left *= self.sign()?.0 }
                Some(c) if c.is_ascii_alphabetic() => {
                    let at = self.at;
                    match self.word().as_str() {
                        "of" | "dari" if percent => { self.signs += 1; left *= self.sign()?.0 }
                        "mod" => { self.signs += 1; let by = self.sign()?.0; if by == 0.0 { return None } left = left.rem_euclid(by) }
                        _ => { self.at = at; self.signs += 1; left *= self.sign()?.0 } // 2 pi
                    }
                }
                _ => return Some((left, percent)),
            }
            percent = false;
        }
    }
    fn sign(&mut self) -> Option<(f64, bool)> {
        if self.eat(b'-') { return self.sign().map(|(v, p)| (-v, p)) }
        if self.eat(b'+') { return self.sign() }
        self.power()
    }
    fn power(&mut self) -> Option<(f64, bool)> {
        let mut base = self.one()?;
        let mut percent = false;
        loop {
            if self.eat(b'!') {
                self.signs += 1;
                if base < 0.0 || base.fract() != 0.0 || base > 170.0 { return None }
                base = (1..=base as u32).map(f64::from).product();
            } else if self.peek() == Some(b'%') {
                // A percentage, unless something comes right behind it that it divides: 17 % 5.
                let at = self.at;
                self.at += 1;
                self.signs += 1;
                if self.peek().is_some_and(|c| c.is_ascii_digit() || c == b'(') {
                    let by = self.one()?;
                    if by == 0.0 { return None }
                    base = base.rem_euclid(by);
                } else { self.at = at + 1; base /= 100.0; percent = true }
            } else if self.eat(b'^') {
                self.signs += 1;
                return Some((base.powf(self.sign()?.0), false));
            } else { return Some((base, percent)) }
        }
    }
    fn one(&mut self) -> Option<f64> {
        self.deep += 1;
        if self.deep > 200 { return None }
        let c = self.peek()?;
        if self.eat(b'(') {
            let v = self.sum()?;
            self.eat(b')'); // the last one may be missing while it is typed
            return Some(v);
        }
        if c == b'0' && matches!(self.s.get(self.at + 1), Some(b'x' | b'b' | b'o')) {
            let base = match self.s[self.at + 1] { b'x' => 16, b'b' => 2, _ => 8 };
            self.at += 2;
            let from = self.at;
            while self.s.get(self.at).is_some_and(u8::is_ascii_alphanumeric) { self.at += 1 }
            self.signs += 1;
            return u64::from_str_radix(std::str::from_utf8(&self.s[from..self.at]).ok()?, base).ok().map(|v| v as f64);
        }
        if c.is_ascii_digit() || c == b'.' {
            let from = self.at;
            while self.s.get(self.at).is_some_and(|c| c.is_ascii_digit() || matches!(c, b'.' | b',')) { self.at += 1 }
            if self.s.get(self.at) == Some(&b'e') && self.s.get(self.at + 1).is_some_and(|c| c.is_ascii_digit() || *c == b'-') && self.s.get(self.at + 2).is_none_or(|c| !c.is_ascii_alphabetic()) {
                self.at += 2;
                while self.s.get(self.at).is_some_and(u8::is_ascii_digit) { self.at += 1 }
                return std::str::from_utf8(&self.s[from..self.at]).ok()?.parse().ok();
            }
            return number(std::str::from_utf8(&self.s[from..self.at]).ok()?);
        }
        if c.is_ascii_alphabetic() {
            let word = self.word();
            match word.as_str() {
                "pi" => return Some(std::f64::consts::PI),
                "tau" => return Some(std::f64::consts::TAU),
                "e" => return Some(std::f64::consts::E),
                _ => {}
            }
            let turn: fn(f64) -> f64 = match word.as_str() {
                "sqrt" | "akar" => f64::sqrt, "cbrt" => f64::cbrt, "abs" => f64::abs, "round" => f64::round, "floor" => f64::floor, "ceil" => f64::ceil, "exp" => f64::exp,
                "ln" => f64::ln, "log" => f64::log10, "log2" => f64::log2, "sin" => f64::sin, "cos" => f64::cos, "tan" => f64::tan, "asin" => f64::asin, "acos" => f64::acos, "atan" => f64::atan,
                _ => return None,
            };
            self.signs += 1;
            let mut v = self.power()?.0;
            self.skip();
            if self.s[self.at..].starts_with(b"deg") { self.at += 3; v = v.to_radians() } // sin 30 deg
            return Some(turn(v));
        }
        None
    }
}

pub fn sum(text: &str) -> Option<Sum> {
    if text.len() > 200 || !text.bytes().any(|c| c.is_ascii_digit()) && !matches!(text, "pi" | "tau") { return None }
    let mut clean = format!(" {} ", text.to_lowercase().replace("**", "^").replace(['×', '∙', '·'], "*").replace(['÷', ':'], "/").replace('−', "-").replace('π', " pi ").replace('√', " sqrt ").replace('²', "^2").replace('³', "^3").replace('°', " deg "));
    for (word, sign) in [(" x ", " * "), (" kali ", " * "), (" times ", " * "), (" dibagi ", " / "), (" bagi ", " / "), (" divided by ", " / "), (" over ", " / "), (" plus ", " + "), (" tambah ", " + "), (" minus ", " - "), (" kurang ", " - "), (" persen ", " % "), (" percent ", " % "), (" pangkat ", " ^ ")] { clean = clean.replace(word, sign) }
    let clean = clean.trim().trim_end_matches('=').trim();
    // 3x4
    let bytes = clean.as_bytes();
    let clean: Vec<u8> = bytes.iter().enumerate().map(|(i, c)| if *c == b'x' && i > 0 && bytes[i - 1].is_ascii_digit() && bytes.get(i + 1).is_some_and(u8::is_ascii_digit) && !(bytes[i - 1] == b'0' && (i < 2 || !bytes[i - 2].is_ascii_digit())) { b'*' } else { *c }).collect();
    if !clean.is_ascii() { return None }
    let mut reader = Reader { s: &clean, at: 0, deep: 0, signs: 0 };
    let value = reader.sum()?;
    reader.skip();
    let whole = matches!(text, "pi" | "tau");
    (reader.at == clean.len() && (reader.signs > 0 || whole) && value.is_finite()).then_some(Sum { value })
}

/// 255 in hex, 0xff to decimal, 10 ke biner.
pub fn based(text: &str) -> Option<(String, String)> {
    let text = text.to_lowercase();
    let (what, into) = [" in ", " to ", " ke ", " as ", " dalam "].iter().find_map(|w| text.rsplit_once(w))?;
    let n = sum(what).map(|s| s.value).or_else(|| number(what.trim()))?;
    if n.fract() != 0.0 || !(0.0..9e15).contains(&n) { return None }
    let n = n as u64;
    let (said, name) = match into.trim() {
        "hex" | "hexadecimal" | "heksadesimal" => (format!("0x{n:X}"), "Hexadecimal"),
        "bin" | "binary" | "biner" => (format!("0b{n:b}"), "Binary"),
        "oct" | "octal" | "oktal" => (format!("0o{n:o}"), "Octal"),
        "dec" | "decimal" | "desimal" => (n.to_string(), "Decimal"),
        "roman" | "romawi" if (1..4000).contains(&n) => {
            let (mut left, mut out) = (n, String::new());
            for (v, r) in [(1000, "M"), (900, "CM"), (500, "D"), (400, "CD"), (100, "C"), (90, "XC"), (50, "L"), (40, "XL"), (10, "X"), (9, "IX"), (5, "V"), (4, "IV"), (1, "I")] { while left >= v { out += r; left -= v } }
            (out, "Roman numerals")
        }
        _ => return None,
    };
    Some((said, name.into()))
}

/// As short as it is exact: at most twelve digits, and nothing of the noise of a computer behind them.
pub fn say(v: f64, grouped: bool) -> String {
    if v == 0.0 { return "0".into() }
    let size = v.abs().log10().floor() as i32;
    if !(-6..15).contains(&size) {
        let text = format!("{v:.9e}");
        let (head, tail) = text.split_once('e').unwrap_or((&text, "0"));
        return format!("{}e{tail}", if head.contains('.') { head.trim_end_matches('0').trim_end_matches('.') } else { head });
    }
    let text = format!("{:.*}", (11 - size).clamp(0, 12) as usize, v);
    let text = if text.contains('.') { text.trim_end_matches('0').trim_end_matches('.') } else { &text };
    if text == "-0" || text == "0" { return "0".into() }
    if !grouped { return text.into() }
    let (sign, rest) = text.strip_prefix('-').map_or(("", text), |r| ("−", r));
    let (whole, part) = rest.split_once('.').map_or((rest, None), |(w, p)| (w, Some(p)));
    let mut out = String::from(sign);
    for (i, c) in whole.chars().enumerate() { if i > 0 && (whole.len() - i) % 3 == 0 { out.push(',') } out.push(c) }
    if let Some(p) = part { out.push('.'); out += p }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    fn is(text: &str, v: f64) { let s = sum(text).unwrap_or_else(|| panic!("{text}")); assert!((s.value - v).abs() < 1e-9 * v.abs().max(1.0), "{text} = {}", s.value) }

    #[test]
    fn sums() {
        is("2+3*4", 14.0); is("(2+3)*4", 20.0); is("2^3^2", 512.0); is("-2^2", -4.0); is("10/4", 2.5); is("17 % 5", 2.0); is("7 mod 4", 3.0); is("12 x 3", 36.0); is("12x3", 36.0); is("3 kali 4", 12.0); is("10 dibagi 4", 2.5); is("5!", 120.0);
        is("20% of 350", 70.0); is("20% dari 350", 70.0); is("200 + 10%", 220.0); is("200 - 10%", 180.0); is("50%", 0.5); is("sqrt 16", 4.0); is("√16 + 1", 5.0); is("2 pi", std::f64::consts::TAU); is("sin 30 deg", 0.5); is("2(3+4)", 14.0); is("(1+2", 3.0);
        is("1,234 + 1", 1235.0); is("1,5 * 2", 3.0); is("1.000.000 / 2", 500000.0); is("1.234,5 + 0", 1234.5); is("0xff + 1", 256.0); is("1e3 + 1", 1001.0); is("5²", 25.0); is("8 ÷ 2 =", 4.0); is("pi", std::f64::consts::PI);
    }
    #[test]
    fn what_is_none() {
        for text in ["42", "", "7-zip", "c++", "hello", "1/0", "3 blind mice", "e", "2026", "mp3", "5 mod 0", "((((", "+", "0x", "1+", "x", "10 km"] { assert!(sum(text).is_none(), "{text}") }
        let _ = sum(&"(".repeat(199));
        let _ = sum(&"-".repeat(199));
    }
    #[test]
    fn bases() {
        assert_eq!(based("255 in hex").unwrap().0, "0xFF"); assert_eq!(based("0xff to dec").unwrap().0, "255"); assert_eq!(based("10 ke biner").unwrap().0, "0b1010"); assert_eq!(based("2026 in roman").unwrap().0, "MMXXVI"); assert!(based("10 km in mi").is_none());
    }
    #[test]
    fn said() {
        assert_eq!(say(1234567.5, true), "1,234,567.5"); assert_eq!(say(0.1 + 0.2, true), "0.3"); assert_eq!(say(-1234.0, true), "−1,234"); assert_eq!(say(1e20, true), "1e20"); assert_eq!(say(1.0 / 3.0, false), "0.333333333333"); assert_eq!(say(100.0, false), "100"); assert_eq!(say(1e-9, true), "1e-9");
    }
}
