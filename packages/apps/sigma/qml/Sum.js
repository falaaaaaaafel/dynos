.pragma library

// Works out what is typed: "2(3+4)^2", "200 + 10%", "sin 30", "5 km in miles", "G * 5.97e24 / 6371000^2".
// There is no eval in it: a text becomes tokens, tokens become numbers.

var CONSTANTS = {
    "π": Math.PI, pi: Math.PI, "τ": 2 * Math.PI, tau: 2 * Math.PI, e: Math.E, "φ": (1 + Math.sqrt(5)) / 2, phi: (1 + Math.sqrt(5)) / 2,
    g: 9.80665, G: 6.6743e-11, c: 299792458, h: 6.62607015e-34, "ħ": 1.054571817646156e-34, kB: 1.380649e-23, NA: 6.02214076e23,
    R: 8.31446261815324, qe: 1.602176634e-19, me: 9.1093837139e-31, mp: 1.67262192595e-27, "ε0": 8.8541878188e-12, "μ0": 1.25663706127e-6, "σ": 5.670374419e-8
}
var NAMES = [
    { sign: "g", name: "Standard gravity", unit: "m/s²" }, { sign: "G", name: "Gravitational constant (Newton)", unit: "m³/kg s²" }, { sign: "c", name: "Speed of light", unit: "m/s" },
    { sign: "h", name: "Planck constant", unit: "J s" }, { sign: "ħ", name: "Reduced Planck constant", unit: "J s" }, { sign: "kB", name: "Boltzmann constant", unit: "J/K" },
    { sign: "NA", name: "Avogadro constant", unit: "1/mol" }, { sign: "R", name: "Gas constant", unit: "J/mol K" }, { sign: "qe", name: "Charge of an electron", unit: "C" },
    { sign: "me", name: "Mass of an electron", unit: "kg" }, { sign: "mp", name: "Mass of a proton", unit: "kg" }, { sign: "ε0", name: "Electric constant", unit: "F/m" },
    { sign: "μ0", name: "Magnetic constant", unit: "N/A²" }, { sign: "σ", name: "Stefan-Boltzmann constant", unit: "W/m²K⁴" }, { sign: "φ", name: "Golden ratio", unit: "" }
]

// ---- units: how much of the SI unit one of them is; [factor, offset] for temperatures -----
var UNITS = {
    Length: { m: 1, km: 1e3, cm: 0.01, mm: 1e-3, "μm": 1e-6, nm: 1e-9, "in": 0.0254, ft: 0.3048, yd: 0.9144, mi: 1609.344, nmi: 1852, au: 149597870700, ly: 9460730472580800, pc: 3.0856775814913673e16 },
    Mass: { kg: 1, g: 1e-3, mg: 1e-6, t: 1e3, oz: 0.028349523125, lb: 0.45359237, st: 6.35029318 },
    Time: { s: 1, ms: 1e-3, min: 60, h: 3600, d: 86400, wk: 604800, yr: 31557600 },
    Temperature: { "°C": [1, 273.15], "°F": [5 / 9, 459.67 * 5 / 9], K: [1, 0] },
    Speed: { "m/s": 1, "km/h": 1 / 3.6, mph: 0.44704, kn: 1852 / 3600 },
    Area: { "m²": 1, "km²": 1e6, "cm²": 1e-4, ha: 1e4, ac: 4046.8564224, "ft²": 0.09290304, "mi²": 2589988.110336 },
    Volume: { L: 1e-3, mL: 1e-6, "m³": 1, "cm³": 1e-6, gal: 3.785411784e-3, qt: 9.46352946e-4, pt: 4.73176473e-4, cup: 2.365882365e-4, floz: 2.95735295625e-5, tbsp: 1.478676478125e-5, tsp: 4.92892159375e-6 },
    Force: { N: 1, kN: 1e3, kgf: 9.80665, lbf: 4.4482216152605 },
    Pressure: { Pa: 1, hPa: 100, kPa: 1e3, bar: 1e5, atm: 101325, psi: 6894.757293168361, mmHg: 133.322387415 },
    Energy: { J: 1, kJ: 1e3, cal: 4.184, kcal: 4184, Wh: 3600, kWh: 3.6e6, eV: 1.602176634e-19, BTU: 1055.05585262 },
    Power: { W: 1, kW: 1e3, MW: 1e6, hp: 745.6998715822702 },
    Angle: { rad: 1, "°": Math.PI / 180, turn: 2 * Math.PI, grad: Math.PI / 200 },
    Data: { B: 1, kB: 1e3, MB: 1e6, GB: 1e9, TB: 1e12, KiB: 1024, MiB: 1048576, GiB: 1073741824, TiB: 1099511627776, bit: 0.125 }
}
var ALSO = { meter: "m", metre: "m", kilometer: "km", kilometre: "km", centimeter: "cm", centimetre: "cm", inch: "in", inches: "in", foot: "ft", feet: "ft", yard: "yd", mile: "mi", gram: "g", kilogram: "kg", kilo: "kg", ton: "t", tonne: "t",
    ounce: "oz", pound: "lb", lbs: "lb", stone: "st", second: "s", sec: "s", minute: "min", hour: "h", hr: "h", day: "d", week: "wk", year: "yr", celsius: "°C", fahrenheit: "°F", kelvin: "K", C: "°C", F: "°F", kmh: "km/h", kph: "km/h", knot: "kn",
    m2: "m²", km2: "km²", cm2: "cm²", ft2: "ft²", mi2: "mi²", hectare: "ha", acre: "ac", liter: "L", litre: "L", l: "L", ml: "mL", m3: "m³", cm3: "cm³", gallon: "gal", cups: "cup", newton: "N", pascal: "Pa", joule: "J", calorie: "cal",
    watt: "W", horsepower: "hp", degree: "°", deg: "°", radian: "rad", "byte": "B", KB: "kB" }

function unitOf(word) {
    var tries = [word, ALSO[word], ALSO[word.toLowerCase()], ALSO[word.toLowerCase().replace(/s$/, "")]]
    for (var i = 0; i < tries.length; ++i)
        for (var kind in UNITS)
            if (tries[i] !== undefined && UNITS[kind].hasOwnProperty(tries[i])) return { kind: kind, name: tries[i], size: UNITS[kind][tries[i]] }
    return null
}
function convert(value, from, to) {
    var a = unitOf(from), b = unitOf(to)
    if (!a || !b) throw new Error("Unknown unit: " + (a ? to : from))
    if (a.kind !== b.kind) throw new Error(a.name + " is " + a.kind.toLowerCase() + ", " + b.name + " is " + b.kind.toLowerCase())
    if (a.name === b.name) return value
    return a.kind === "Temperature" ? (value * a.size[0] + a.size[1] - b.size[1]) / b.size[0] : value * a.size / b.size
}

// ---- functions -----------------------------------------------------------------------------
function sinDeg(x) {                      // exact where a sine is exact
    x = ((x % 360) + 360) % 360
    if (x > 180) return -sinDeg(x - 180)
    if (x > 90) x = 180 - x
    return x === 0 ? 0 : x === 30 ? 0.5 : x === 90 ? 1 : Math.sin(x * Math.PI / 180)
}
function clean(x) { return Math.abs(x) < 4e-16 ? 0 : x }
function defined(x) { if (!isFinite(x) || Math.abs(x) > 1e15) throw new Error("Not defined"); return x }
function real(x) { if (isNaN(x)) throw new Error("No real result"); return x }
function factorial(n) {
    if (n < 0 || n !== Math.floor(n)) throw new Error("Only whole numbers have a factorial")
    if (n > 170) throw new Error("Too large")
    var r = 1
    for (var i = 2; i <= n; ++i) r *= i
    return r
}
function functions(degrees) {
    var to = degrees ? Math.PI / 180 : 1, sin = degrees ? sinDeg : function (x) { return clean(Math.sin(x)) }, cos = degrees ? function (x) { return sinDeg(x + 90) } : function (x) { return clean(Math.cos(x)) }
    return {
        sin: sin, cos: cos, tan: function (x) { var c = cos(x); if (c === 0) throw new Error("Not defined"); return defined(degrees && ((x % 180) + 180) % 180 === 45 ? 1 : degrees && ((x % 180) + 180) % 180 === 135 ? -1 : sin(x) / c) },
        asin: function (x) { return real(Math.asin(x)) / to }, acos: function (x) { return real(Math.acos(x)) / to }, atan: function (x) { return Math.atan(x) / to },
        sinh: Math.sinh, cosh: Math.cosh, tanh: Math.tanh, asinh: Math.asinh, acosh: function (x) { return real(Math.acosh(x)) }, atanh: function (x) { return defined(real(Math.atanh(x))) }, ln: function (x) { return logOf(x, Math.log) }, log: function (x) { return logOf(x, Math.log10) }, lg: function (x) { return logOf(x, Math.log10) }, log2: function (x) { return logOf(x, Math.log2) },
        exp: Math.exp, sqrt: root, "√": root, cbrt: Math.cbrt, abs: Math.abs, floor: Math.floor, ceil: Math.ceil, round: Math.round
    }
}
function logOf(x, f) { if (x <= 0) throw new Error("Only positive numbers have a logarithm"); return f(x) }
function root(x) { if (x < 0) throw new Error("No real result"); return Math.sqrt(x) }

// ---- reading ---------------------------------------------------------------------------------
function tokens(text) {
    var out = [], re = /\s*(?:(\d+(?:\.\d*)?(?:[eE][+\-]?\d+)?|\.\d+(?:[eE][+\-]?\d+)?)|(√|[A-Za-zπτφħεμσ][A-Za-z0-9₀]*)|(\*\*|[+\-−*×·\/÷^!%()²³°]))/y
    text = text.replace(/,(?=\d{3}(\D|$))/g, "").replace(/,/g, ".")
    while (re.lastIndex < text.length) {
        var from = re.lastIndex, m = re.exec(text)
        if (!m) { if (/^\s*$/.test(text.slice(from))) break; throw new Error("What is “" + text.slice(from).trim().charAt(0) + "”?") }
        if (m[1] !== undefined) out.push({ number: parseFloat(m[1]) })
        else if (m[2] !== undefined) out.push({ word: m[2] })
        else out.push({ sign: { "−": "-", "×": "*", "·": "*", "÷": "/", "**": "^" }[m[3]] || m[3] })
    }
    return out
}

// `ans` is the last result. Gives { value, unit }.
function work(text, degrees, ans) {
    var m = /^(.*?)\s*([A-Za-z°μ][A-Za-z\/°μ]*[²³23]?)\s+(?:in|to|as|=)\s+(\S+)\s*$/.exec(text)
    if (m && m[1].trim() && unitOf(m[2]) && unitOf(m[3])) return { value: convert(work(m[1], degrees, ans).value, m[2], m[3]), unit: unitOf(m[3]).name }

    var all = tokens(text), at = 0, known = functions(degrees)
    function is(s) { return at < all.length && all[at].sign === s }
    function sum() {
        var a = product()
        while (is("+") || is("-")) {
            var minus = all[at++].sign === "-", b = product(), v = b.percent ? a.value * b.value : b.value // 200 + 10 % is 220
            a = { value: minus ? a.value - v : a.value + v }
        }
        return a
    }
    function product() {
        var a = signed()
        for (;;) {
            if (is("*")) { ++at; a = { value: a.value * signed().value } }
            else if (is("/")) { ++at; var b = signed().value; if (b === 0) throw new Error("Division by zero"); a = { value: a.value / b } }
            else if (at < all.length && (all[at].number !== undefined || all[at].word || is("("))) a = { value: a.value * power().value } // 2π
            else return a
        }
    }
    function signed() {
        if (is("-")) { ++at; var a = signed(); return { value: -a.value, percent: a.percent } }
        if (is("+")) { ++at; return signed() }
        return power()
    }
    function power() {
        var a = after()
        if (is("^")) { ++at; var r = Math.pow(a.value, signed().value); return { value: real(r) } } // from the right: 2^3^2 = 512
        return a
    }
    function after() {
        var a = { value: atom() }
        for (;;) {
            if (is("!")) { ++at; a = { value: factorial(a.value) } }
            else if (is("%")) { ++at; a = { value: a.value / 100, percent: true } }
            else if (is("²")) { ++at; a = { value: a.value * a.value } }
            else if (is("³")) { ++at; a = { value: a.value * a.value * a.value } }
            else if (is("°")) { ++at; a = { value: degrees ? a.value : a.value * Math.PI / 180 } }
            else return a
        }
    }
    function atom() {
        var t = all[at++]
        if (!t) throw new Error("")          // it is not finished yet
        if (t.number !== undefined) return t.number
        if (t.sign === "(") { var v = sum().value; if (is(")")) ++at; else if (at < all.length) throw new Error("A bracket is missing"); return v }
        if (t.word === "ans") return ans || 0
        if (t.word && known.hasOwnProperty(t.word)) return known[t.word](is("(") ? atom() : is("-") ? signed().value : power().value)
        if (t.word && CONSTANTS.hasOwnProperty(t.word)) return CONSTANTS[t.word]
        throw new Error(t.word ? "What is “" + t.word + "”?" : "")
    }
    if (!all.length) return { value: 0, unit: "", empty: true }
    var r = sum()
    if (at < all.length) throw new Error("What is “" + (all[at].sign || all[at].word) + "”?")
    if (!isFinite(r.value)) throw new Error("Too large")
    return { value: r.value, unit: "" }
}

// Twelve digits are shown and fifteen are kept: 0.1 + 0.2 is 0.3.
function show(x, spaced) {
    if (x === 0) return "0"
    var size = Math.abs(x)
    if (size >= 1e15 || size < 1e-7) return x.toExponential(9).replace(/\.?0+e/, "e").replace("e+", "e")
    var s = size >= 1e12 && x === Math.round(x) ? String(x) : String(parseFloat(x.toPrecision(12)))
    if (s.indexOf("e") >= 0) return s
    var parts = s.split(".")
    if (spaced !== false) parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, ",")
    return parts.join(".")
}
