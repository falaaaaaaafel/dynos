"""Work that is too much for a model of this size goes to Claude Code, if the user wants that.

It is the only way out of this computer for what the user says, so it is never taken by Dynio itself: only the user's own words lead here,
the language model is not told of it, and each time the question shows what goes out. Claude Code then runs in a terminal, in
the folder that was shown, where the user sees what it does and is asked before it changes anything.
"""
import os
import re
import shutil

from . import state

# "cloud" is how it is often heard; "send it to the cloud" is something else.
NAME, HEARD = r"claude(?:\s+code)?", r"(?:claude|clod|klaud|klod|cloud)(?:\s+code)?"
LEAD = r"(?:(?:please|now|then|can you|could you|tolong|coba|bisa(?:kah)? kamu)\s+)*"
TO = re.compile(rf"""^{LEAD}(?:
    (?:ask|tell|let|have|get) \s+ {HEARD} (?:\s+to)? |
    (?:give|hand|pass|forward|send|leave) \s+ (?:this|that|it|(?:the|this)\s+(?:task|question|problem)) (?:\s+(?:on|over))? \s+ to \s+ {NAME} |
    (?:minta(?:kan)?|suruh|tanya(?:kan)?) \s+ (?:(?:ke|pada|kepada|sama)\s+)? {HEARD} (?:\s+(?:untuk|buat|supaya))? |
    (?:teruskan|serahkan|kasih(?:kan)?|berikan|kirim(?:kan)?|oper) \s+ (?:(?:ini|itu|tugas(?:nya|\s+ini|\s+itu)?)\s+)? (?:ke|pada|kepada) \s+ {NAME}
    )(?=[\s:,.]|$)[\s:,.]*(?P<task>.*)$""", re.I | re.S | re.X)
FOLDER = re.compile(r"\s+(?:in|inside|di|dalam|di dalam)\s+(?:the\s+|my\s+)?(?:(?:folder|project|directory|repo(?:sitory)?|proyek|direktori)\s+(?P<a>\S[^\n]{0,80}?)|(?P<b>[~./][^\s]{0,200}))$", re.I)
THIS = re.compile(r"(?:this|that|it|this one|ini|itu|yang tadi|tadi)?", re.I)


def wanted(said):
    """{"task": ..., "folder": ...} when the user wants something handed to Claude, else None. An empty task means what was asked before."""
    m = TO.match(said.strip())
    if not m:
        return None
    task, folder = m["task"].strip(), ""
    where = FOLDER.search(" " + task)
    if where:
        task, folder = (" " + task)[:where.start()].strip(), (where["a"] or where["b"]).strip()
    return {"task": "" if THIS.fullmatch(task) else task, **({"folder": folder} if folder else {})}


def program():
    """Claude Code, where its own installer puts it, or from a package."""
    return shutil.which("claude") or next((p for p in [os.path.expanduser("~/.local/bin/claude")] if os.access(p, os.X_OK)), None)


def clean(task):
    """The words as a message: at the beginning some characters would be an order to Claude Code itself (/command, !shell, #note, --option)."""
    return re.sub(r"^[\s/!#@-]+", "", "".join(c for c in task if c.isprintable() or c in "\n\t")).strip()


def folder(name, front=None):
    """The folder Claude shall work in. front: the one of the project in front. Without any, an empty one: then it sees nothing but the words."""
    if name:
        home = os.path.expanduser("~")
        places = [name] if name[0] in "~./" else [os.path.join(p, name) for p in ("", "Projects", "Code", "code", "src", "dev", "Developer", "Documents")]
        found = next((p for p in (os.path.realpath(os.path.join(home, os.path.expanduser(p))) for p in places) if os.path.isdir(p)), None)
        if not found:
            raise ValueError(f"There is no folder {name}.")
        return found
    if front:
        return os.path.realpath(front)
    os.makedirs(empty(), mode=0o700, exist_ok=True)
    return empty()


def empty():
    return os.path.realpath(os.path.join(state.folder("XDG_CACHE_HOME", "~/.cache"), "claude"))


def question(task, where):
    home = os.path.expanduser("~")
    shown = "~" + where[len(home):] if where == home or where.startswith(home + "/") else where
    return "Hand this to Claude? It goes over the internet to Anthropic.", f"{task}\n\n" + (
        "Claude gets only these words." if where == empty() else f"Folder: {shown}\nClaude can read the files in it" + (", and that is your whole home folder." if where == home else "."))
