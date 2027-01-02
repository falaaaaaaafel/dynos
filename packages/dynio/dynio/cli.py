"""dynio: talk to the assistant from a terminal.

  dynio listen              start listening, as Fn + Command does
  dynio stop                stop listening and answer, or stop talking
  dynio ask "..."           ask in writing; the answer is printed
  dynio say "..."           read a text aloud
  dynio voices              list the voices
  dynio voice NAME          choose a voice and hear it
  dynio models              list the language models and whether they are here
  dynio download NAME       fetch a language model
  dynio set NAME VALUE      model auto|small|large, history on|off, learn on|off, place "Jakarta, Indonesia"
  dynio status              what it is doing now

With a skill, for work with code and texts. Only the result is printed on stdout, so it fits into a pipe:

  dynio skills              list the skills
  dynio skill NAME [TEXT]   use one; "dynio NAME [TEXT]" does the same
  dynio code "..."          write a program or a script
  make 2>&1 | dynio explain         explain an error, or code
  dynio commit                      a message for what is staged in Git; or: git diff | dynio commit
  dynio review FILE                 look for mistakes
  dynio fix < old.py > new.py       correct a program; the exit code is 1 if the result is not in order

Without a pipe or a file they work with the text that is selected, or else with what was copied.
"""
import json
import os
import select
import socket
import stat
import subprocess
import sys

from . import socket_path


BUILT_IN = ("listen", "stop", "ask", "say", "voices", "voice", "models", "download", "set", "status")


class Line:
    """The socket, one JSON object per line."""

    def __init__(self, path):
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.connect(path)
        self.file = self.socket.makefile("rwb")

    def send(self, **message):
        self.file.write(json.dumps(message, ensure_ascii=False).encode("utf-8", "replace") + b"\n")
        self.file.flush()

    def __iter__(self):
        return map(json.loads, self.file)

    def wait(self, *events):
        for event in self:
            if event["event"] == "error":
                sys.exit(event["text"])
            if event["event"] in events:
                return event
        sys.exit("Dynio stopped.")


def follow(line, show=print, ask=input):
    """Prints a turn until it ends. A question in the middle of it is put to the person at the terminal."""
    begun, seen = False, ""
    for e in line:
        kind = e["event"]
        if kind == "answer" and not e["done"]:
            show(e["text"], end="", flush=True)
            seen += e["text"]
        elif kind == "answer" and "result" in e:         # of a skill: what came in pieces may have been corrected since
            show(("" if e["result"] in seen else "\n\n" + e["result"]) + (f"\n\n{e['note']}" if e["note"] and e["note"] not in seen else ""))
        elif kind == "answer":
            show(f"\n(Source: {', '.join(e['sources'])})" if e["sources"] else "")
        elif kind == "doing":
            show(f"[{e['text']}]", file=sys.stderr)
        elif kind == "error":
            show(e["text"], file=sys.stderr)
            if not begun:
                return
        elif kind == "download":
            show(f"\r{e['done'] / e['total']:.0%} of {e['total'] / 1e9:.1f} GB", end="", flush=True, file=sys.stderr)
            if e["done"] == e["total"]:
                return show(file=sys.stderr)
        elif kind == "confirm":
            try:
                yes = ask(f"{e['title']}\n{e['detail']}\nType yes to go ahead: ").strip().lower() in ("y", "yes", "ya")
            except (EOFError, KeyboardInterrupt):
                yes = False
            line.send(do="confirm", id=e["id"], yes=yes)
            if not yes and not begun:
                return
        elif kind == "state":
            if e["state"] == "idle" and begun:
                return
            begun = begun or e["state"] != "idle"


# ---- Skills

MOST = 8_000_000                     # bytes that are read from a pipe


def note(text):
    print(text, file=sys.stderr)


def has_pipe():
    """Whether something was to come in. /dev/null, as an editor or a timer gives it, is nothing of the kind."""
    return sys.stdin is not None and not stat.S_ISCHR(os.fstat(sys.stdin.fileno()).st_mode)


def piped(wait):
    """What comes through a pipe or from a file. wait: False when it is not needed, and nobody may ever close it."""
    if sys.stdin is None or sys.stdin.isatty() or not wait and not select.select([sys.stdin], [], [], 0.2)[0]:
        return ""
    raw = sys.stdin.buffer.read(MOST + 1)
    if b"\0" in raw:
        sys.exit("That is not text.")
    if len(raw) > MOST:
        note("That never ends, or is very long: I read only the first 8 MB.")
    return raw[:MOST].decode("utf-8", "replace")


def git(*args):
    try:
        p = subprocess.run(["git", "--no-pager", *args], stdin=subprocess.DEVNULL, capture_output=True)
    except OSError:
        return ""
    return p.stdout[:MOST].decode("utf-8", "replace").strip("\n") if p.returncode == 0 else ""


def from_git(what):
    """What is asked for from the project in this folder. Only reads."""
    plain = ("--no-color", "--no-ext-diff")
    if what == "git diff":
        staged = git("diff", *plain, "--staged")
        found = staged or git("diff", *plain)
        if found:
            note("[Reading what is staged]" if staged else "[Nothing is staged: reading all changes]")
        return found
    if what == "git log":
        tag = git("describe", "--tags", "--abbrev=0")
        found = tag and git("log", "--no-color", "--format=- %s", f"{tag}..HEAD")
        if found:
            note(f"[Reading the commits since {tag}]")
        else:
            found = git("log", "--no-color", "--format=- %s", "-n", "40")
            if found:
                note("[Reading the last 40 commits]")
        return found
    for base in ("origin/HEAD", "main", "master") if what == "git branch" else ():
        start = git("merge-base", base, "HEAD")
        if start and start != git("rev-parse", "HEAD"):
            note(f"[Reading what this branch has more than {base}]")
            return "Commits:\n" + git("log", "--no-color", "--format=- %s", f"{start}..HEAD") + "\n\n" + git("diff", *plain, start, "HEAD")
    return ""


def files(words, skill):
    """(the words that are no files, what stands in those that are)."""
    found = [w for w in words if "file" in skill.input and os.path.isfile(w)]
    texts = []
    for path in found:
        try:
            with open(path, "rb") as f:
                raw = f.read(MOST)
        except OSError as e:
            sys.exit(f"{path}: {e.strerror}")
        if b"\0" in raw:
            sys.exit(f"{path} is not a text file.")
        texts.append((f"File {path}:\n" if len(found) > 1 else "") + raw.decode("utf-8", "replace"))
    return [w for w in words if w not in found] + ([f"The file is called {os.path.basename(found[0])}."] if len(found) == 1 else []), "\n\n".join(texts)


def skilled(name, words):
    """One piece of work with a skill; what this returns is the exit code. The result goes to stdout, all else to stderr."""
    from . import skills
    known = skills.every()
    several = name in ("explain", "code")
    skill = None if several else skills.find(name, known)
    if not skill and not several:
        sys.exit(f"There is no skill called {name}. `dynio skills` lists them.")
    data = piped(name == "explain" or not words or bool(skill and skill.input))
    if several:
        skill = skills.short(name, " ".join(words), data, known)
    if not data:
        words, data = files(words, skill)
        if several and data:
            skill = skills.short(name, " ".join(words), data, known)
    if not data.strip() and has_pipe() and skills.must(skill):
        sys.exit("Nothing came in.")             # never something else instead: that would be an answer to another question
    for what in skill.input if not data.strip() else ():
        data = data.strip() or from_git(what)
    text = " ".join(words).strip()
    if data.strip():
        try:
            data, left = skills.fit(skill, text, data)
        except ValueError as e:
            sys.exit(str(e))
        if left:
            note(left)
    try:
        line = Line(socket_path())
    except OSError:
        sys.exit("Dynio is not running. Start it with: systemctl --user start dynio.socket")
    to_screen = sys.stdout.isatty()
    line.send(do="skill", name=skill.name, text=text, data=data.strip("\n"), speak=False, copy=to_screen)
    begun = shown = False
    try:
        for e in line:
            kind = e["event"]
            if kind == "answer" and e["done"]:
                if e.get("skill") != skill.name:
                    continue
                print("" if shown else e["result"], flush=True)
                if e["note"]:
                    note(e["note"])
                return 0 if e["good"] else 1
            if kind == "answer" and to_screen and skill.gives == "speech":
                shown = True
                print(e["text"], end="", flush=True)
            elif kind == "doing":
                note(f"[{e['text']}]")
            elif kind == "error":
                sys.exit(e["text"])
            elif kind == "state":
                if e["state"] == "idle" and begun:
                    sys.exit("It was interrupted.")
                begun = begun or e["state"] == "thinking"
    except KeyboardInterrupt:
        line.send(do="cancel")
        return 130
    except BrokenPipeError:                      # whoever read the result has gone
        return 1
    sys.exit("Dynio stopped.")


def main(args=None):
    args = sys.argv[1:] if args is None else args
    if args == ["daemon"]:
        from .daemon import main as serve
        return serve()
    do, rest = (args[0], args[1:]) if args else ("help", [])
    if do == "skills" and not rest:
        from . import skills
        for s in skills.every().values():
            about = s.about if len(s.about) <= 90 else s.about[:87] + "..."
            print(f"{'*' if s.own else ' '} {s.name:<16} {about}{' (too long: only its beginning is used)' if s.cut else ''}")
        return None
    if do == "skill" and rest:
        sys.exit(skilled(rest[0], rest[1:]))
    if do not in BUILT_IN and do not in ("help", "-h", "--help", "skill", "skills"):
        from . import skills
        if do in ("explain", "code") or skills.find(do, skills.every()):
            sys.exit(skilled(do, rest))
    if do not in BUILT_IN:
        return print(__doc__.strip())
    if len(rest) != {"ask": 1, "say": 1, "voice": 1, "download": 1, "set": 2}.get(do, 0):
        sys.exit("Usage: dynio help")
    try:
        line = Line(socket_path())
    except OSError:
        sys.exit("Dynio is not running. Start it with: systemctl --user start dynio.socket")
    if do in ("listen", "stop"):
        line.send(do=do)
        line.send(do="state")                    # its answer shows that the first message has been read
        line.wait("state")
    elif do == "ask":
        line.send(do="ask", text=rest[0], speak=False)
        follow(line)
    elif do == "say":
        line.send(do="say", text=rest[0])
        follow(line)
    elif do == "download":
        line.send(do="download", model=rest[0])
        follow(line)
    elif do == "voices":
        line.send(do="voices")
        found = line.wait("voices")
        for v in found["voices"]:
            print(f"{'*' if v['name'] == found['voice'] else ' '} {v['name']:<9} {v['gender']:<7} {v['about']}")
    elif do == "voice":
        line.send(do="set", voice=rest[0])
        line.wait("settings")
        line.send(do="preview", voice=rest[0])
        follow(line)
    elif do == "set":
        value = {"on": True, "off": False}.get(rest[1], rest[1]) if rest[0] in ("history", "learn") else rest[1]
        line.send(do="set", **{rest[0]: value})
        line.wait("settings")
    elif do == "models":
        line.send(do="models")
        for m in line.wait("models")["models"]:
            print(f"{m['name']:<7} {m['about']:<22} {m['bytes'] / 1e9:4.1f} GB  {m['licence']:<12} {'here' if m['here'] else 'not here'}")
    elif do == "status":
        line.send(do="state")
        for name, value in line.wait("state").items():
            if name != "event":
                print(f"{name}: {value}")
