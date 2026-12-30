#!/usr/bin/env python3
# The calculator's engine against exact results. Needs PySide6.
import math, pathlib, re, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine
app = QCoreApplication([]); js = QJSEngine(); failed = 0
code = (pathlib.Path(__file__).parent / "../qml/Sum.js").read_text(encoding="utf-8")
r = js.evaluate(re.sub(r"^\.pragma.*$", "", code, flags=re.M)); assert not r.isError(), r.toString()
def work(text, degrees=True, ans=0):
    f = js.evaluate("(function(t,d,a){try{var r=work(t,d,a);return show(r.value,false)+(r.unit?' '+r.unit:'')}catch(e){return 'error: '+e.message}})")
    return f.call([js.toScriptValue(text), js.toScriptValue(degrees), js.toScriptValue(ans)]).toString()
def ok(text, want, **k):
    global failed; seen = work(text, **k); good = seen == want; failed += not good
    if not good: print(f"FAILED {text!r}: {seen!r} instead of {want!r}")
checks = [("0.1+0.2", "0.3"), ("1/3*3", "1"), ("2+3*4", "14"), ("(2+3)*4", "20"), ("-2^2", "-4"), ("2^3^2", "512"), ("2^-1", "0.5"), ("200 + 10%", "220"), ("200 - 10%", "180"), ("50%", "0.5"), ("200*10%", "20"),
          ("5!", "120"), ("170!", "7.257415615e306"), ("171!", "error: Too large"), ("(-1)!", "error: Only whole numbers have a factorial"), ("2(3+4)", "14"), ("2π", "6.28318530718"), ("3(4)5", "60"), ("sin 30", "0.5"), ("sin(180)", "0"), ("cos 60", "0.5"),
          ("cos 90", "0"), ("tan 45", "1"), ("tan(135)", "-1"), ("tan 90", "error: Not defined"), ("sin -30", "-0.5"), ("asin 1", "90"), ("asin 2", "error: No real result"), ("√16", "4"), ("√-1", "error: No real result"), ("√(9)+1", "4"), ("cbrt 27", "3"),
          ("ln e", "1"), ("log 1000", "3"), ("log2 1024", "10"), ("ln 0", "error: Only positive numbers have a logarithm"), ("1/0", "error: Division by zero"), ("9²", "81"), ("2³", "8"), ("1,234.5*2", "2469"), ("3,5*2", "7"), ("1e3+1", "1001"), (".5+.5", "1"),
          ("999999999999+1", "1000000000000"), ("9007199254740991", "9.007199255e15"), ("5 km in miles", "3.10685596119 mi"), ("100 °C in °F", "212 °F"), ("-40 F in C", "-40 °C"), ("0 K to °C", "-273.15 °C"), ("1 hour in s", "3600 s"), ("5 in in cm", "12.7 cm"),
          ("90 km/h in m/s", "25 m/s"), ("1 GiB in MB", "1073.741824 MB"), ("(2+3) kg in g", "5000 g"), ("5 km in kg", "error: km is length, kg is mass"), ("180 ° in rad", "3.14159265359 rad"), ("1 atm in hPa", "1013.25 hPa"),
          ("G*5.9722e24/6371000^2", str(float(f"{6.6743e-11*5.9722e24/6371000**2:.12g}"))), ("ans*2", "14"), ("2 $ 3", "error: What is “$”?"), ("foo", "error: What is “foo”?"), ("2)", "error: What is “)”?"), ("2+", "error: "), ("", "0"), ("(2+3", "5")]
for text, want in checks: ok(text, want, ans=7)
ok("sin(π)", "0", degrees=False); ok("tan(π/2)", "error: Not defined", degrees=False); ok("cos(π)", "-1", degrees=False); ok("90°", "1.57079632679", degrees=False)
# There and back again through every pair of units.
bad = js.evaluate("(function(){var n=0,bad=[];for(var k in UNITS)for(var a in UNITS[k])for(var b in UNITS[k]){++n;var x=convert(convert(12.5,a,b),b,a);if(Math.abs(x-12.5)>1e-9)bad.push(a+' '+b+' '+x)}return n+' '+bad.join('; ')})()").toString()
if " " in bad.strip(): failed += 1; print("FAILED units", bad)
print(f"{len(checks) + 4} sums and {bad.strip()} pairs of units"); print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
