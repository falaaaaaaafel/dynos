#!/usr/bin/env python3
"""What About This Mac says about this Mac, and about computers it does not know. Needs PySide6."""
import pathlib, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

app = QCoreApplication([]); js = QJSEngine(); failed = 0
code = (pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell/panels/Facts.js").read_text().replace(".pragma library", "")
js.evaluate(code + "\nthis.of = of")
def ask(*lines):
    global ORDER
    said = js.globalObject().property("of").call([js.toScriptValue(list(lines))]); js.globalObject().setProperty("said", said); ORDER = js.evaluate("Object.keys(said)").toVariant()
    return said.toVariant()
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

mine = ask("MacBookPro15,4", "Intel(R) Core(TM) i5-8257U CPU @ 1.40GHz", "8 GB", "1.0 (Newton)", "7.3.11-arch1-2", "84 GB free of 100 GB")
ok("this Mac", mine["Model"] == "MacBook Pro, 13-inch, 2019" and mine["Processor"] == "Intel Core i5-8257U, 1.4 GHz" and ORDER == ["Model", "Processor", "Memory", "Version", "Kernel", "Storage"], mine)
other = ask("MacBookAir9,1", "AMD EPYC 9V45 96-Core Processor", "7 GB", "", "7.3", "1 GB free of 3 GB")
ok("the kernel is a number, not who packed it", mine["Kernel"] == "7.3.11", mine)
ok("another one", other["Model"] == "MacBook Air 9,1" and other["Processor"] == "AMD EPYC 9V45", other)
ok("what is not known gets no line", "Version" not in other, other)
ok("a name without a pattern stays", ask("Standard PC (Q35 + ICH9, 2009)", "", "", "", "", "")["Model"] == "Standard PC (Q35 + ICH9, 2009)")
print(f"{failed} failed." if failed else "All passed."); sys.exit(failed > 0)
