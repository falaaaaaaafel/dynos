//! 10 km in miles, 72f to c, 5 ft 11 in cm, 2 GiB in MB. Without a goal it says what people elsewhere would say.

use crate::sums::{say, sum};

/// Names (the first is how it is written), the group, how many of the first of its group one is, what is added, and its counterpart.
type Unit = (&'static str, &'static [&'static str], u8, f64, f64, &'static str);
#[rustfmt::skip]
const UNITS: &[Unit] = &[
    ("mm", &["millimetre", "millimetres", "millimeter", "millimeters", "milimeter"], 0, 0.001, 0.0, "in"), ("cm", &["centimetre", "centimetres", "centimeter", "centimeters", "sentimeter"], 0, 0.01, 0.0, "in"),
    ("m", &["metre", "metres", "meter", "meters"], 0, 1.0, 0.0, "ft"), ("km", &["kilometre", "kilometres", "kilometer", "kilometers"], 0, 1000.0, 0.0, "mi"), ("in", &["inch", "inches", "inci", "″", "\""], 0, 0.0254, 0.0, "cm"),
    ("ft", &["foot", "feet", "kaki", "′", "'"], 0, 0.3048, 0.0, "m"), ("yd", &["yard", "yards"], 0, 0.9144, 0.0, "m"), ("mi", &["mile", "miles", "mil"], 0, 1609.344, 0.0, "km"), ("nmi", &["nautical mile", "nautical miles"], 0, 1852.0, 0.0, "km"),
    ("µm", &["um", "micron", "microns"], 0, 1e-6, 0.0, "mm"), ("nm", &["nanometre", "nanometer", "nanometers"], 0, 1e-9, 0.0, "µm"), ("ly", &["light year", "light years", "tahun cahaya"], 0, 9.4607304725808e15, 0.0, "km"), ("au", &["astronomical unit"], 0, 149597870700.0, 0.0, "km"),
    ("g", &["gram", "grams", "gr"], 1, 0.001, 0.0, "oz"), ("kg", &["kilo", "kilos", "kilogram", "kilograms"], 1, 1.0, 0.0, "lb"), ("mg", &["milligram", "milligrams", "miligram"], 1, 1e-6, 0.0, "g"), ("t", &["tonne", "tonnes", "ton", "tons"], 1, 1000.0, 0.0, "lb"),
    ("lb", &["lbs", "pound", "pounds", "pon"], 1, 0.45359237, 0.0, "kg"), ("oz", &["ounce", "ounces", "ons"], 1, 0.028349523125, 0.0, "g"), ("st", &["stone"], 1, 6.35029318, 0.0, "kg"),
    ("°C", &["c", "celsius", "celcius", "centigrade"], 2, 1.0, 273.15, "°F"), ("°F", &["f", "fahrenheit"], 2, 5.0 / 9.0, 255.3722222222222, "°C"), ("K", &["kelvin"], 2, 1.0, 0.0, "°C"),
    ("ml", &["millilitre", "milliliter", "milliliters", "mililiter"], 3, 0.001, 0.0, "fl oz"), ("cl", &["centilitre"], 3, 0.01, 0.0, "ml"), ("l", &["litre", "litres", "liter", "liters"], 3, 1.0, 0.0, "gal"), ("m³", &["m3", "cubic metre", "cubic meter", "meter kubik"], 3, 1000.0, 0.0, "l"),
    ("gal", &["gallon", "gallons", "galon"], 3, 3.785411784, 0.0, "l"), ("fl oz", &["fluid ounce", "fluid ounces", "floz"], 3, 0.0295735295625, 0.0, "ml"), ("cup", &["cups", "cangkir"], 3, 0.2365882365, 0.0, "ml"), ("pt", &["pint", "pints"], 3, 0.473176473, 0.0, "ml"), ("qt", &["quart", "quarts"], 3, 0.946352946, 0.0, "l"),
    ("tbsp", &["tablespoon", "tablespoons", "sendok makan", "sdm"], 3, 0.01478676478125, 0.0, "ml"), ("tsp", &["teaspoon", "teaspoons", "sendok teh", "sdt"], 3, 0.00492892159375, 0.0, "ml"),
    ("m²", &["m2", "sqm", "square metre", "square metres", "square meter", "square meters", "meter persegi"], 4, 1.0, 0.0, "ft²"), ("km²", &["km2", "square kilometre", "square kilometer", "kilometer persegi"], 4, 1e6, 0.0, "mi²"), ("ft²", &["ft2", "sqft", "sq ft", "square foot", "square feet"], 4, 0.09290304, 0.0, "m²"),
    ("mi²", &["mi2", "square mile", "square miles"], 4, 2589988.110336, 0.0, "km²"), ("ha", &["hectare", "hectares", "hektar"], 4, 10000.0, 0.0, "acre"), ("acre", &["acres", "ac"], 4, 4046.8564224, 0.0, "ha"),
    ("km/h", &["kmh", "kph", "kmph", "km/jam"], 5, 1.0 / 3.6, 0.0, "mph"), ("mph", &["mi/h", "miles per hour"], 5, 0.44704, 0.0, "km/h"), ("m/s", &["mps", "metres per second"], 5, 1.0, 0.0, "km/h"), ("kn", &["knot", "knots", "knots"], 5, 0.514444444444444, 0.0, "km/h"), ("mach", &[], 5, 343.0, 0.0, "km/h"),
    ("ms", &["millisecond", "milliseconds", "milidetik"], 6, 0.001, 0.0, "s"), ("s", &["sec", "secs", "second", "seconds", "detik"], 6, 1.0, 0.0, "min"), ("min", &["mins", "minute", "minutes", "menit"], 6, 60.0, 0.0, "h"), ("h", &["hr", "hrs", "hour", "hours", "jam"], 6, 3600.0, 0.0, "min"),
    ("days", &["day", "d", "hari"], 6, 86400.0, 0.0, "h"), ("weeks", &["week", "wk", "minggu", "pekan"], 6, 604800.0, 0.0, "days"), ("months", &["month", "bulan"], 6, 2629746.0, 0.0, "days"), ("years", &["year", "yr", "tahun"], 6, 31556952.0, 0.0, "days"),
    ("bit", &["bits"], 7, 0.125, 0.0, "B"), ("B", &["byte", "bytes"], 7, 1.0, 0.0, "KB"), ("KB", &["kilobyte", "kilobytes"], 7, 1e3, 0.0, "KiB"), ("MB", &["megabyte", "megabytes"], 7, 1e6, 0.0, "MiB"), ("GB", &["gigabyte", "gigabytes", "gig"], 7, 1e9, 0.0, "GiB"), ("TB", &["terabyte", "terabytes"], 7, 1e12, 0.0, "TiB"), ("PB", &["petabyte"], 7, 1e15, 0.0, "TB"),
    ("KiB", &["kibibyte"], 7, 1024.0, 0.0, "KB"), ("MiB", &["mebibyte"], 7, 1048576.0, 0.0, "MB"), ("GiB", &["gibibyte"], 7, 1073741824.0, 0.0, "GB"), ("TiB", &["tebibyte"], 7, 1099511627776.0, 0.0, "TB"), ("Mbit", &["megabit", "megabits"], 7, 125e3, 0.0, "MB"), ("Gbit", &["gigabit", "gigabits"], 7, 125e6, 0.0, "MB"),
    ("J", &["joule", "joules"], 8, 1.0, 0.0, "cal"), ("kJ", &["kilojoule", "kilojoules"], 8, 1e3, 0.0, "kcal"), ("cal", &["calorie", "calories", "kalori"], 8, 4.184, 0.0, "J"), ("kcal", &["kilocalorie", "kkal"], 8, 4184.0, 0.0, "kJ"), ("Wh", &["watt hour"], 8, 3600.0, 0.0, "kJ"), ("kWh", &["kilowatt hour"], 8, 3.6e6, 0.0, "MJ"), ("MJ", &["megajoule"], 8, 1e6, 0.0, "kWh"),
    ("W", &["watt", "watts"], 9, 1.0, 0.0, "hp"), ("kW", &["kilowatt", "kilowatts"], 9, 1e3, 0.0, "hp"), ("hp", &["horsepower", "tenaga kuda", "pk"], 9, 745.69987158227, 0.0, "kW"),
    ("bar", &["bars"], 10, 1e5, 0.0, "psi"), ("psi", &[], 10, 6894.757293168, 0.0, "bar"), ("Pa", &["pascal"], 10, 1.0, 0.0, "psi"), ("kPa", &["kilopascal"], 10, 1e3, 0.0, "psi"), ("hPa", &["hectopascal", "mbar"], 10, 100.0, 0.0, "atm"), ("atm", &["atmosphere", "atmosfer"], 10, 101325.0, 0.0, "bar"), ("mmHg", &[], 10, 133.322387415, 0.0, "kPa"),
    ("deg", &["degree", "degrees", "derajat", "°"], 11, std::f64::consts::PI / 180.0, 0.0, "rad"), ("rad", &["radian", "radians"], 11, 1.0, 0.0, "deg"),
    ("l/100km", &["l/100 km"], 12, 1.0, 0.0, "mpg"), ("mpg", &["miles per gallon"], 12, 235.214583, 0.0, "l/100km"),
];

fn unit(name: &str) -> Option<&'static Unit> {
    let name = name.trim();
    // As it is written first: Mbit and MB are not the same as mbit and mb, but nobody types them so.
    UNITS.iter().find(|u| u.0 == name).or_else(|| { let low = name.to_lowercase(); UNITS.iter().find(|u| u.1.contains(&low.as_str()) || u.0.to_lowercase() == low || low.strip_prefix('°').is_some_and(|l| u.1.contains(&l) && u.2 == 2)) })
}

fn turn(v: f64, from: &Unit, to: &Unit) -> f64 {
    if from.2 == 12 && from.0 != to.0 { return if v == 0.0 { f64::INFINITY } else { 235.214583 / v } }
    (v * from.3 + from.4 - to.4) / to.3
}

/// What is typed in front of the unit, and the unit.
fn amount(text: &str) -> Option<(f64, &'static Unit)> {
    let text = text.trim();
    let at = text.char_indices().find(|(i, c)| (c.is_alphabetic() || matches!(c, '°' | '″' | '′' | '"' | '\'')) && unit(&text[*i..]).is_some()).map(|(i, _)| i)?;
    let (number, name) = text.split_at(at);
    let number = number.trim();
    let v = if number.is_empty() { return None } else { sum(number).map(|s| s.value).or_else(|| sum(&format!("{number} + 0")).map(|s| s.value))? };
    Some((v, unit(name)?))
}

pub struct Turned { pub said: String, pub value: String, pub from: String }

pub fn turned(text: &str) -> Option<Turned> {
    let text = text.trim();
    if !text.starts_with(|c: char| c.is_ascii_digit() || matches!(c, '-' | '.' | '(' | '−')) { return None }
    // 5 ft 11 in cm: the last word that parts is meant, and "in" is a unit too.
    for word in [" in ", " to ", " ke ", " as ", " dalam ", " = ", " into ", "->", " → "] {
        for at in (0..text.len()).rev().filter(|i| text.is_char_boundary(*i) && text[*i..].starts_with(word)) { // also those that share a space: 12 in in cm
            let (what, goal) = (&text[..at], text[at + word.len()..].trim_end_matches(['?', '=']).trim());
            let Some(to) = unit(goal) else { continue };
            let Some((v, from, said)) = both(what).or_else(|| (word == " in ").then(|| both(&format!("{what} in"))).flatten()) else { continue };
            if from.2 != to.2 { continue }
            let out = turn(v, from, to);
            return out.is_finite().then(|| Turned { said: format!("{} {}", short(out), to.0), value: say(round(out), false), from: said });
        }
    }
    let (v, from, said) = both(text)?;
    if from.2 == 6 { return None } // "5 min" is no question
    let to = unit(from.5)?;
    let out = turn(v, from, to);
    out.is_finite().then(|| Turned { said: format!("{} {}", short(out), to.0), value: say(round(out), false), from: said })
}

/// One amount, or two of the same kind: 5 ft 11 in, 2 h 30 min.
fn both(text: &str) -> Option<(f64, &'static Unit, String)> {
    if let Some((v, u)) = amount(text) { return Some((v, u, format!("{} {}", say(v, true), u.0))) }
    for (at, _) in text.match_indices(' ').chain(text.char_indices().filter(|(i, c)| *i > 0 && c.is_ascii_digit()).map(|(i, _)| (i, ""))) {
        if let (Some((a, u)), Some((b, w))) = (amount(&text[..at]), amount(&text[at..])) {
            if u.2 == w.2 && u.3 > w.3 && u.2 != 2 { return Some((a + b * w.3 / u.3, u, format!("{} {} {} {}", say(a, true), u.0, say(b, true), w.0))) }
        }
    }
    None
}

fn round(v: f64) -> f64 { if v == 0.0 || !v.is_finite() { return v } let by = 10f64.powi(7 - v.abs().log10().floor() as i32); if by.is_finite() && by > 0.0 { (v * by).round() / by } else { v } }
fn short(v: f64) -> String { say(round(v), true) }

#[cfg(test)]
mod tests {
    use super::*;
    fn is(text: &str, said: &str) { assert_eq!(turned(text).unwrap_or_else(|| panic!("{text}")).said, said, "{text}") }

    #[test]
    fn with_a_goal() {
        is("10 km in mi", "6.2137119 mi"); is("10km to miles", "6.2137119 mi"); is("72f to c", "22.222222 °C"); is("100 °C in °F", "212 °F"); is("5 kg ke lb", "11.023113 lb"); is("12 in in cm", "30.48 cm"); is("5 ft 11 in to cm", "180.34 cm"); is("2 GiB in MB", "2,147.4836 MB");
        is("90 menit ke jam", "1.5 h"); is("2 h 30 min in min", "150 min"); is("1,5 m in cm", "150 cm"); is("(2+3) km in m", "5,000 m"); is("0 c to f", "32 °F"); is("-40 f in c", "-40 °C".replace('-', "−").as_str()); is("30 mpg in l/100km", "7.8404861 l/100km"); is("1 acre in m2", "4,046.8564 m²");
    }
    #[test]
    fn without_one() { is("10 km", "6.2137119 mi"); is("180 cm", "70.866142 in"); is("30c", "86 °F"); is("70kg", "154.32358 lb"); }
    #[test]
    fn what_is_none() { for text in ["10", "km", "10 km in kg", "5 min", "3 blind mice", "", "mp3", "10 in the morning", "7-zip", "2 f 1", "😀 km"] { assert!(turned(text).is_none(), "{text}") } }
    #[test]
    fn every_counterpart_is_there() { for u in UNITS { let c = unit(u.5).unwrap_or_else(|| panic!("{}", u.0)); assert_eq!(c.2, u.2, "{}", u.0); assert_eq!(unit(u.0).unwrap().0, u.0); } }
}
