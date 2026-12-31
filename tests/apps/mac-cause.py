"""mac-cause.py LOG: in one line, what stopped a Mac app. LOG is what the app said, and the stacks of mac-stack.py."""
import re
import sys

said = open(sys.argv[1], errors="replace").read()
stacks = said.partition("STACKS of")[2]
QUIET = re.compile(r"mach_msg|semaphore|psynch|__select|kevent|_pthread|start_wqthread|thread_start|__ulock|workq|nanosleep|syscall|__wait|dserver|dispatch_|^0x|objc_msgSend|CFRunLoop(Run|ServiceMachPort|DoSource)|abort|pthread_kill|__kill|raise|terminate|"
                   r"__cxa|_objc_terminate|clone|sigexc|linux_", re.I)


def way(thread):
    names = [re.sub(r" \+ \d+  \(", " (", row.strip()) for row in thread.splitlines()[1:]]
    return [n for n in names if n and not QUIET.search(n)][:4]


def first(*patterns):
    for pattern, words in patterns:
        if m := re.search(pattern, said, re.S if "(?s)" in pattern else 0):
            return words(m)


cause = first(
    (r"Library not loaded: (\S+)", lambda m: f"needs the library {m[1]}"),
    (r"(?:Symbol not found|symbol not found|Undefined symbols?)[^\n]*?[ :']+(_\S+?)'?(?:\n|,| )[\s\S]{0,400}?(?:Expected in|expected in)[^\n/]*(\S+)", lambda m: f"needs the symbol {m[1]} of {m[2].strip(chr(39)).rpartition('/')[2]}"),
    (r"(?:Symbol not found|symbol not found)[^\n]*?[ :']+(_[\w$.]+)", lambda m: f"needs the symbol {m[1]}"),
    (r"([-+]\[[^\]]+\]): unrecognized selector", lambda m: f"needs the method {m[1]}"),
    (r"uncaught exception '([^']+)'(?:, reason: '([^\n]*?)'(?:,|\n))?", lambda m: f"stops with {m[1]}: {(m[2] or '')[:160]}"),
    (r"[Ff]atal error: ([^\n]+)", lambda m: f"stops with: {m[1][:160]}"),
    (r"terminating[^\n]*?(?:exception|due to)([^\n]*)", lambda m: f"stops with an exception{m[1][:160]}"),
    (r"(Cannot mmap[^\n]*|cannot execute[^\n]*|Bad CPU type[^\n]*)", lambda m: m[1][:160]))
if stacks:
    threads = re.split(r"\n  thread ", stacks)[1:]
    here = way(threads[0]) if threads else []
    crash = re.search(r"Program terminated with signal (\w+)", said)
    if crash:
        cause = (cause + "; " if cause else "") + f"{crash[1]} in " + " < ".join(here or ["code without names"])
    elif not cause:
        cause = "no window yet, stands in " + " < ".join(here or ["code without names"])
if not cause:
    rows = [r for r in said.splitlines() if r.strip() and not re.match(r"windows:|ended with|find: ", r)]
    end = re.search(r"ended with (\d+)", said)
    cause = (f"ended with {end[1]}: " if end else "") + (rows[-1].strip()[:200] if rows else "said nothing")
print(cause)
