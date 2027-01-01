"""dynio: talk to the assistant from a terminal.

  dynio listen              start listening, as Fn + Command does
  dynio stop                stop listening and answer, or stop talking
  dynio ask "..."           ask in writing; the answer is printed
  dynio say "..."           read a text aloud
  dynio voices              list the voices
  dynio voice NAME          choose a voice and hear it
  dynio models              list the language models and whether they are here
  dynio download NAME       fetch a language model
  dynio set NAME VALUE      model auto|small|large, history on|off, place "Jakarta, Indonesia"
  dynio status              what it is doing now
"""
import json
import socket
import sys

from . import socket_path


class Line:
    """The socket, one JSON object per line."""

    def __init__(self, path):
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.connect(path)
        self.file = self.socket.makefile("rwb")

    def send(self, **message):
        self.file.write(json.dumps(message).encode() + b"\n")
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
    begun = False
    for e in line:
        kind = e["event"]
        if kind == "answer" and not e["done"]:
            show(e["text"], end="", flush=True)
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


def main(args=None):
    args = sys.argv[1:] if args is None else args
    if args == ["daemon"]:
        from .daemon import main as serve
        return serve()
    do, rest = (args[0], args[1:]) if args else ("help", [])
    if do not in ("listen", "stop", "ask", "say", "voices", "voice", "models", "download", "set", "status"):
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
        value = {"on": True, "off": False}.get(rest[1], rest[1]) if rest[0] == "history" else rest[1]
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
