"""What somebody who writes programs asks all day, answered without a language model: at once, offline, and the same every time.

  project   the project in front: git, its files, its code, its commands
  machine   ports, processes, services, the journal, packages
  convert   JSON, encodings, hashes, number systems, colours, cron lines, codes and the like

parse() turns a sentence into one of these three; Dev does it. Everything here only reads, but for project_run(): the commands of a
project are programs that somebody else may have written, and a commit or a push is seen by others, so each is shown and asked for
first. No command line is ever put together from words: a program gets a list of arguments, and what comes from outside never
stands where an option could stand.
"""
import asyncio
import base64
import binascii
import colorsys
import errno
import functools
import hashlib
import html
import http
import json
import os
import re
import secrets
import shlex
import shutil
import signal
import string
import sys
import tempfile
import time
import tomllib
import unicodedata
import urllib.parse
import uuid
from collections import Counter
from datetime import datetime, timedelta, timezone

from . import asks, facts, times
from .tongue import both

# ---- What is meant

HERE = r"(?:this |the |my |our |ini |current )*"
CODE = r"(?:git|repo|repository|project|codebase|code|source(?: code)?|proyek|projek|kode|kodenya|repo(?:nya)?|proyeknya|folder ini|directory)"
# Where: "in this project", "di proyek ini", "in the project dynos".
WHERE = re.compile(rf"(?: (?:in|on|of|for|from|inside|across|di|dari|pada|untuk|dalam) {HERE}(?:git )?{CODE}(?: (?:ini|saya|ku|this))*(?: (?:called |named |bernama |namanya )?(?!(?:apa|mana|berapa|siapa|kapan|ini|itu|ya|yang|saja|aja|ada|now|today|yesterday|hari|kemarin|have|has|do)\b)(?P<name>~?[\w./-]*[\w-]))?| (?:proyek|projek|project|repo|kode) ini)(?: (?:apa|berapa|mana|saja|aja|ya))*$")
# What has just been copied or marked: the texts for most of the conversions.
KINDS_OF_TEXT = r"(?:(?:text|json|string|token|jwt|lines?|words?|contents?|isi|teks|tulisan|baris|kata|data|list|daftar)(?:nya)? )*"
CLIP = rf"(?:{HERE}{KINDS_OF_TEXT}(?:(?:in|on|from|of|di|dari|pada|dalam) )?(?:the |my )?(?:clipboard(?:ku|nya)?|papan klip)|(?:what |(?:the |this )?{KINDS_OF_TEXT[:-1]}+(?:that |which |yang )?|(?:apa )?yang )(?:i |i've |i have |tadi |baru |barusan |saya |aku |gue |di)*(?:just )?(?:copied|salin|copy|copas))"
MARKED = rf"(?:{HERE}(?:selected|highlighted|marked) (?:text|json|lines?|words?|string|token)|{HERE}{KINDS_OF_TEXT}(?:(?:in|of|from|di|dari) )?(?:the |my )?selection|{KINDS_OF_TEXT}yang (?:saya |aku |gue )?(?:pilih|dipilih|blok|diblok|sorot|disorot|tandai))"
ASK = r"(?:what(?:'s| is| are| does| do)?|show me|show|tell me|give me|apa(?: itu| arti(?:nya)?)?|arti(?:nya)?|berapa|lihat|tampilkan|jelaskan|explain)"
GET = r"(?:(?:generate|create|make|give|get|bikin|bikinkan|bikinin|buat|buatkan|buatin|i need|beri|kasih) )?(?:me |saya |aku )?(?:a |an |sebuah |satu )?"
MEANS = r"(?: (?:mean|means|do|stand for|artinya|arti|artinya apa|apa|apa artinya|itu apa|maksudnya|maksudnya apa|apa maksudnya|itu|berarti apa))*"
NAME = r"[\w@.+:-]+"

# One bag of words for each matter, as in asks.py: one word of the matter, one that shows the wish, and no word that does not belong.
SMALL = asks.SMALL | set("of from by yet or any me apa-apa kah dalam pada oleh untuk in this project projects repo repository git code codebase proyek projek proyeknya reponya kode kodenya ini folder aja saja semua all tampilkan sebutkan".split())
BAGS = {
    "branches": ("branch branches branchnya", "branches all list semua daftar saja aja", "local lokal"),
    "branch": ("branch branchnya", "", "current active aktif name nama namanya berada checked-out dipakai"),
    "conflicts": ("conflict conflicts konflik konfliknya", "merge git file files berkas repo project proyek kode code", "merge file files berkas di unresolved"),
    "stash": ("stash stashes stashed stashnya", "show list what what's apa isi isinya ada any lihat cek check is there", "isi isinya list daftar inside"),
    "ahead": ("push pushed unpushed pull ahead behind ketinggalan dipush di-push sync synced sinkron", "unpushed need anything something ada perlu harus ahead behind ketinggalan synced sinkron not", "need anything something unpushed commits commit branch ahead behind or main remote server perlu harus to yet belum apakah in"),
}
BAGS = {name: tuple(set(words.split()) for words in bag) for name, bag in BAGS.items()}

# Programs that print their version when they are told `--version`, and nothing else; and what people call them.
TOOLS = {"python": "python3", "python3": "python3", "pip": "pip", "node": "node", "nodejs": "node", "node js": "node", "node.js": "node", "npm": "npm", "pnpm": "pnpm", "yarn": "yarn", "bun": "bun", "deno": "deno", "git": "git", "gcc": "gcc", "g++": "g++", "clang": "clang",
         "rust": "rustc", "rustc": "rustc", "cargo": "cargo", "go": "go", "golang": "go", "java": "java", "docker": "docker", "podman": "podman", "ruby": "ruby", "php": "php", "perl": "perl", "make": "make", "cmake": "cmake", "meson": "meson", "ninja": "ninja", "bash": "bash",
         "zsh": "zsh", "fish": "fish", "vim": "vim", "nvim": "nvim", "neovim": "nvim", "hyprland": "hyprctl", "systemd": "systemctl", "pacman": "pacman", "postgres": "psql", "postgresql": "psql", "psql": "psql", "sqlite": "sqlite3", "sqlite3": "sqlite3", "curl": "curl",
         "ffmpeg": "ffmpeg", "typescript": "tsc", "tsc": "tsc", "kotlin": "kotlin", "zig": "zig", "lua": "lua", "rg": "rg", "ripgrep": "rg", "gdb": "gdb", "qemu": "qemu-system-x86_64"}
ONE_WORD = {"go": "version", "lua": "-v", "ffmpeg": "-version", "tmux": "-V"}      # these know no --version
TOOL = "|".join(sorted(map(re.escape, TOOLS), key=len, reverse=True))
DAEMONS = r"(?:docker|podman|containerd|nginx|apache|httpd|caddy|postgres(?:ql)?|mysql|mysqld|mariadb|redis|valkey|mongodb|mongod|sshd?|bluetooth|cups|networkmanager|systemd-\w+|pipewire|wireplumber|ollama|libvirtd|cronie|avahi-daemon|ufw|firewalld|nftables|grafana|prometheus)"
UNITS = {"postgres": "postgresql", "apache": "httpd", "ssh": "sshd", "networkmanager": "NetworkManager", "network manager": "NetworkManager", "mysql": "mariadb", "mongo": "mongodb", "modemmanager": "ModemManager"}
# Words that are never the name of a program or a package.
NO_NAME = set("contain contains have has say weigh include cost deliver arrive center centre carpet insurance solar lampu ac it this that there everything anything something the a an app apps ini itu dia semua apa yang sudah software data internet wisata deal holiday tour kiriman umroh haji hemat lebaran nikah pernikahan lunch dinner kitchen".split())

NO_SERVICE = set("book file ini this saya cabin my web site pelanggan customer kamar room apa mana publik public center account yang kesehatan health terdekat postal secret train bus weather phone delivery mail military civil church bank motor ac mobil car taxi food internet online".split())


# What the three tools know. Nothing else gets through Tools.call().
PROJECT = ("use", "kind", "branch", "branches", "changes", "size", "commits", "count", "day", "who", "ahead", "conflicts", "stash", "tag", "remote", "commit", "push", "pull", "fetch", "stash changes", "switch", "new branch", "tests", "build", "lint", "format", "scripts",
           "version", "dependencies", "todo", "biggest", "lines", "defined", "used", "search")
GIT = PROJECT[2:PROJECT.index("tests")]
MACHINE = ("port", "ports", "top", "service", "failed", "errors", "folder", "largest", "version", "kernel", "uptime", "address", "owner", "installed", "package", "path")


def parse(n, raw, now=None):
    """(tool, arguments), or None. n: the words in lower case, with digits, without the polite ones; raw: as they were written."""
    raw = re.sub(r"(?i)(?:,? (?:please|for me|thanks|thank you|dong|donk|ya|yah|nih|deh|sih|kak))+\s*[.?!]*$", "", raw.strip())
    return _convert(n, raw, now or datetime.now()) or _project(n, raw) or _machine(n, raw)


compiled = functools.lru_cache(maxsize=None)(re.compile)      # re itself forgets after 512 patterns, and would begin anew with each sentence


def _bag(name, words):
    its, wish, more = BAGS[name]
    return any(w in its for w in words) and (not wish or any(w in wish for w in words)) and all(w in its or w in wish or w in more or w in SMALL or w.isdigit() for w in words)


def _asked(n, *patterns):
    return next((m for m in (compiled(p).fullmatch(n) for p in patterns) if m), None)


def _with_case(pattern, raw):
    """A group of the pattern as it was written, with its capitals."""
    return compiled("(?i)" + pattern).fullmatch(re.sub(r"\s+", " ", raw).strip().rstrip("?!").strip())


# ---- The project

LIKE_CODE = re.compile(r".*(?:_|\(\)|::|\w\.\w|\d).*|.*[a-z][A-Z].*")
KINDS_OF_NAME = r"(?:function|method|class|struct|variable|constant|type|enum|trait|interface|macro|module|symbol|fungsi|metode|kelas|variabel|konstanta|tipe|modul)"
TELL = r"(?:(?:what(?:'s| is| are)?|which|show me|show|list|tell me|give me|lihat|liat|tampilkan|sebutkan|daftar|cek|check|apa(?: saja| aja)?|mana) )?(?:the |my |all )*"
LAST = r"(?:last|latest|newest|most recent|recent|previous)"
DO = {
    "tests": r"(?:run|execute|jalankan|jalanin) (?:the |all |my |unit |semua )*(?:tests?|test suite|tes|testnya|tesnya|pengujian)(?: lagi| again)?|(?:start|do|mulai|lakukan) (?:the |all |my |semua )*(?:tests|test suite|unit tests?|unit tes|tes unit)|test (?:this|the|my) (?:project|code|repo|codebase)|(?:tes|uji|test) (?:proyek|projek|kode|repo)(?:nya)?(?: ini)?|(?:do|are) (?:the |my |all )*tests (?:still )?(?:pass|passing|green)|(?:apakah )?(?:tesnya|testnya|tes|test) (?:masih )?(?:lulus|lolos|jalan)(?: semua)?|(?:cargo|npm|go) test|pytest",
    "build": r"(?:build|compile|kompilasi|bangun|rakit) (?:this|the|my|it)? ?(?:project|code|repo|codebase|proyek|projek|kode|kodenya|proyeknya)(?: ini)?|(?:build|compile|kompilasi) (?:proyek|projek|kode)(?:nya)?(?: ini)?|(?:run|start|jalankan|jalanin|mulai) (?:the |a )?(?:build|compilation|kompilasi)(?:nya)?|does (?:it|this|the project|the code) (?:still )?(?:build|compile)|(?:cargo|npm run|go) build",
    "lint": r"(?:run|jalankan|jalanin) (?:the )?(?:linter|lint|clippy|eslint|ruff)|lint(?: (?:this|the|my))? (?:project|code|repo|codebase|it|proyek|projek|kode|kodenya)(?: ini)?|(?:check|cek|periksa) (?:the |my )?(?:code|kode|kodenya) (?:style|with the linter|pakai linter|dengan linter|gaya)|(?:cargo clippy|npm run lint)",
    "format": r"(?!rapi\w+ kode(?:nya)? ini$)(?:format|reformat|rapikan|rapiin) (?:this |the |my )?(?:project|code|source code|codebase|repo|proyek|projek|kode|kodenya)(?: ini| saya)?|(?:run|jalankan|jalanin) (?:the )?(?:code )?(?:formatter|prettier|rustfmt)|(?:cargo fmt|npm run format)",
}


def _project(n, raw):
    here = WHERE.search(n)
    where = {}
    if here:
        if here["name"]:
            m = re.search("(?i)" + WHERE.pattern, re.sub(r"\s+", " ", raw).rstrip("?!. "))
            where = {"where": m["name"] if m and m["name"] else here["name"]}
        bare = n[:here.start()]
    else:
        bare = n
    words = asks.bag(n if not (here and here["name"]) else bare)
    does = lambda what, about="", more="": ("project", {"what": what, **({"about": about} if about else {}), **({"more": more} if more else {}), **where})

    m = _with_case(r"(?:use|work (?:on|in)|switch to|pakai|pake|kerjakan|gunakan|pindah ke) (?:the )?(?:project|repo|repository|proyek|projek) (?P<name>~?[\w./-]+)", raw) if re.search(r"\b(?:project|repo|repository|proyek|projek) \S+$", n) else None
    if m and m["name"].lower() not in ("ini", "this", "manager", "management", "saya"):
        return "project", {"what": "use", "where": m["name"]}
    if _asked(n, r"(?:what|which) (?:kind of |type of )?(?:project|repo|repository) (?:is this|am i (?:in|on|working on)|is (?:open|in front))", r"(?:what|which) (?:programming )?language(?:s)? (?:is|are|does) (?:this |the )(?:project|repo|code)(?: (?:use|written in|in))?",
              r"(?:ini |sekarang )?(?:proyek|projek|project|repo) (?:apa|apaan)(?: (?:ini|sekarang|yang terbuka))?", r"(?:saya |aku )?(?:lagi |sedang )?(?:di|kerja di) (?:proyek|projek|project|repo) (?:apa|mana)", r"(?:proyek|projek|project|repo) ini (?:pakai|pake|ditulis dengan|memakai) bahasa (?:pemrograman )?apa"):
        return does("kind")

    # Git
    if _asked(n, r"(?:git )?(?:checkout|switch)(?: to)?(?: the)?(?: branch)? (?P<b>main|master|develop|dev)", r"git (?:checkout|switch) (?P<b>\S+)", r"(?:check ?out|switch|change|go|move|pindah|ganti|beralih)(?: (?:to|ke))?(?: the)?(?: git)? branch (?:to |ke )?(?P<b>\S+(?: \S+){0,3})", r"(?:check ?out|switch|change|go|move)(?: to)? the (?P<b>\S+(?: \S+){0,2}) branch"):
        m = (_with_case(r".*?\b(?:branch|checkout|switch)(?: to| ke)?(?: the)?(?: branch)? (?P<b>\S+(?: \S+){0,3})", raw) if not n.endswith(" branch") else None) or _with_case(r".*?\bthe (?P<b>.+) branch", raw)
        # "Go to the nearest branch" is about a bank: without the words of git the name has to look like one.
        if m and not re.fullmatch(r"(?i)(?:this|that|apa|mana|what|which|lain|lainnya|baru|other|another|new|a|is .*|am .*|(?:a |the )?(?:different|other|new|nearest|next) .*)", m["b"]) and (re.search(r"\bgit\b|check ?out|switch|branch \S", n) or re.search(r"[/_\d-]|^(?:main|master|develop|dev)$", m["b"])):
            return does("switch", re.sub(r"(?i)^(?:to|ke) ", "", m["b"]))
    m = _with_case(r"(?:create|make|start|add|buat|buatkan|bikin|bikinin|git switch -c|git checkout -b) ?(?:a |an )?(?:new |git )*branch(?: baru)?(?: (?:called|named|with the name|bernama|namanya|dengan nama))? (?P<b>[\w./-]+(?: [\w./-]+){0,4})", raw)
    if m and not re.match(r"(?i)(?:of|for|to|in|untuk|di|office|kantor|manager)\b", m["b"]):
        return does("new branch", m["b"])
    m = _with_case(r"(?:git )?(?:commit|komit)(?: (?:everything|it|this|all|all of it|the changes|my changes|these changes|changes|semua|semuanya|perubahan|perubahannya|perubahan ini|ini|all changes|my work))?(?: (?:with|dengan|pakai|pake))?(?: (?:the |a )?(?:message|pesan|title|judul|msg)|,? saying| -m)[:,]? ?(?P<m>.+?)(?P<p>,? (?:and|then|and then|lalu|dan|terus|kemudian) push(?: it| them)?)?|(?:git )?(?:commit|komit): ?(?P<m2>.+)", raw)
    if m:
        return does("commit", (m["m"] or m["m2"]).strip().strip("\"“”'"), "push" if m["p"] else "")
    if _asked(n, r"(?:git )?(?:commit|komit)(?: (?:everything|it|this|all|the changes|my changes|these changes|semua|semuanya|perubahan|perubahannya|perubahan ini|all changes|my work))"):
        return does("commit")
    if _asked(bare, r"git push", r"push(?: (?:it|them|this|everything|the|my|all|semua|ini|semuanya))* ?(?:commits?|changes|branch|code|work|perubahan|perubahannya|komit|kode|kodenya)?(?: (?:to|ke) (?:the )?(?:github|gitlab|remote|server|origin|git))?") and re.search(r"git|commit|komit|change|branch|code|kode|perubahan|remote|origin|server", n):
        return does("push")
    if _asked(bare, r"git pull", r"(?:pull|tarik|ambil)(?: (?:the|my|latest|new|all|semua|from|dari|yang))* ?(?:commits?|changes|code|version|perubahan|kode|komit)?(?: (?:terbaru|baru))?(?: (?:from|dari) (?:the )?(?:github|gitlab|remote|server|origin|git))?") and re.search(r"git|commit|komit|change|kode|code|perubahan|remote|origin|server", n) and not re.fullmatch(r"ambil (?:semua )?(?:kode|perubahan)", bare):
        return does("pull")
    if _asked(bare, r"git fetch", r"fetch (?:from )?(?:the )?(?:remote|origin|github|gitlab)"):
        return does("fetch")
    if _asked(bare, r"(?:git )?stash(?: (?:the|my|all|these|semua))* ?(?:changes|work|perubahan|perubahannya|perubahan saya)", r"git stash", r"(?:simpan|sisihkan) (?:dulu )?(?:perubahan|perubahannya|perubahan saya) (?:ke |di )stash"):
        return does("stash changes")
    low = raw.lower()
    if _bag("branches", asks.bag(low)) and not re.search(r"\b(?:what (?:is|are) (?:a )?branch(?:es)?|apa itu)\b", low):
        return does("branches")
    if _bag("branch", words) and len(words) > 1 and not re.fullmatch(r"(?:what(?:'s| is)|apa itu|apa) (?:a |an |git |the )*(?:branch|branch itu)|(?:a|the|this|my) branch", n):
        return does("branch")
    if _bag("conflicts", words) and not re.match(r"(?:what (?:is|are) (?:a |an )?(?:git |merge )?conflicts?$|apa itu|how|bagaimana|gimana|cara)", n):
        return does("conflicts")
    if _bag("stash", words) and re.search(r"\b(?:in|list|show|isi\w*|ada|any|lihat|cek|check)\b", n):
        return does("stash")
    if _asked(bare, r"(?:what|which) (?:is|has|was|did)(?: (?:the|been|i|we|not))* (?:changed?|modified|edited|uncommitted)(?: (?:since the last commit|so far|sejauh ini))?", rf"(?:git (?:status|diff)|(?:cek |check |show |lihat )(?:the )?git (?:status|diff)|status git(?:nya)?)", r"(?:what(?:'s| is)) (?:the )?(?:git )?status",
              rf"{TELL}(?:uncommitted|unstaged|staged|pending)(?: (?:changes|files))?(?: are there)?", r"(?:what|which files)(?: have| has| are|'s)?(?: i| been)? (?:changed|modified)", r"(?:what|which files) (?:did|have) (?:i|we) (?:just )?(?:changed?|modif(?:y|ied)|edit(?:ed)?)", rf"{TELL}changed files|{TELL}changes",
              r"(?:do i have|are there|is there|have i)(?: any)? (?:uncommitted|unsaved)(?: (?:changes|work|files))", r"(?:ada |apakah ada )?(?:perubahan|file|berkas)(?: apa)?(?: (?:yang|saja|aja))* belum (?:di-?commit|dikomit|commit|komit)", r"(?:apa|file apa|berkas apa|apa saja)(?: (?:yang|saja|aja|sudah|udah))* (?:berubah|diubah|(?:saya |aku )?ubah)",
              r"(?:lihat |tampilkan |cek |ada )?perubahan(?:nya)?(?: (?:apa|git|apa saja|apa aja))*", r"(?:sudah|udah|apakah sudah) (?:di-?commit|commit|dikomit) semua(?:nya)?", r"is everything committed|did i commit everything"):
        # "What changed?" alone may be about anything: here the sentence has to say that it is about code.
        if here or re.search(r"\bgit\b|commit|komit|uncommitted|staged|which files|changed files", n) and not re.search(r"apa itu|what (?:is|are) (?:a )?commits?$", n):
            return does("changes")
    if _asked(bare, r"how (?:big|large) (?:is|are) (?:my|the|this|these) (?:changes?|diff|commit|patch)", r"how many lines (?:did i|have i|did we|were|are|have been)(?: been)? (?:changed?|added|modified|written|write|add)", r"(?:seberapa|berapa) besar (?:perubahan(?:nya)?|diff(?:nya)?)(?: (?:saya|ini|ku|git))?", r"berapa baris (?:kode )?(?:yang )?(?:sudah |telah )?(?:saya |aku )?(?:ubah|diubah|tambah|ditambah|berubah|ditambahkan)", r"(?:git )?diff ?stat"):
        return does("size")
    when = re.search(r"\b(today|yesterday|this week|hari ini|kemarin|tadi malam|minggu ini|this morning|pagi ini)\b", bare)
    if when:
        rest = re.sub(r"\s+", " ", bare.replace(when[0], " ")).strip()
        if _asked(rest, rf"{TELL}(?:git )?(?:commits?|komit|commitnya)(?: (?:apa|saya|from|dari|of|did i make|have i made|were there|are there|were made|mine|yang dibuat|dibuat|ada))*", r"(?:what|how much|how many)(?: commits)? (?:did|have|has) (?:i|we|been)(?: (?:do|done|commit(?:ted)?|change[d]?|make|made|work(?:ed)?(?: on)?|get done))", r"what was (?:done|committed|changed)",
                  r"(?:ada |berapa )?commit(?: (?:apa|berapa))?(?: saja| aja)?", r"(?:apa|apa saja|apa aja)(?: (?:yang|saja|aja|sudah|udah))* (?:saya |aku |kita |di)?(?:-?commit|kerjakan|kerjain|dikerjakan|ubah|berubah|diubah)") and (here or re.search(r"commit|komit|\bgit\b", n)):
            return does("day", {"yesterday": "yesterday", "kemarin": "yesterday", "this week": "week", "minggu ini": "week"}.get(when[1], "today"))
    m = _asked(bare, rf"{TELL}(?:(?P<a>\d+) )?{LAST} (?:(?P<b>\d+) )?(?:git )?commits?(?: messages?)?", r"(?:git )?log git|git log|(?:show |lihat |list )(?:the )?(?:git )?(?:commit )?(?:history|riwayat|log)(?: commit| git)?", rf"when was the {LAST} commit|who made the {LAST} commit|what (?:was|did) (?:i |we )?(?:in )?(?:the |my )?{LAST} commit(?: about| do| change)?|what did (?:i|we) (?:last commit|commit last)",
               r"(?:lihat |apa |tampilkan |kapan |siapa |isi |pesan )*(?:(?P<c>\d+) )?(?:commit|komit|commitnya)(?: (?:apa|yang))* (?:paling )?(?:terakhir|terbaru|sebelumnya)(?: (?:apa|kapan|siapa|itu apa|isinya apa))*", r"riwayat commit(?:nya)?")
    if m and (here or re.search(r"commit|komit|\bgit\b", n)):
        count = next((v for v in m.groups() if v), None) or ("5" if re.search(r"commits\b|log|history|riwayat", bare) else "1")
        return does("commits", count)
    if _asked(bare, r"how many commits(?: (?:are there|are|does (?:it|this) have|have i made|did i make))?", r"(?:ada )?berapa (?:banyak |jumlah )?commit(?:nya)?", r"jumlah commit(?:nya)?"):
        return does("count")
    m = (_with_case(r"(?:who|when|siapa|kapan)(?: (?:was|has|did|yang|terakhir kali|terakhir|last|kali))* (?P<f>[\w./ -]+?)(?: (?:was|last|terakhir|kali))* (?:changed|modified|edited|touched|updated|diubah|diedit|berubah)(?: (?:last|terakhir|siapa|kapan))?", raw)
         or _with_case(r"(?:who|siapa)(?: (?:was|has|did|yang|terakhir kali|terakhir|last|kali|the|person|to))* (?:changed?|modified|edit(?:ed)?|touched|updated|wrote|mengubah|ubah|ngubah|mengedit|edit|menulis|nulis)(?: (?:the |file |berkas ))*(?P<f>[\w./ -]+?)(?: (?:last|terakhir|terakhir kali|the last time))?", raw) or _with_case(r"git blame (?P<f>[\w./-]+)", raw))
    if m:
        file = re.sub(r"(?i)^(?:the )?(?:file |berkas )?| (?:file|last|terakhir)$", "", re.sub(r"(?i) (?:dot|titik) ", ".", m["f"])).strip()
        if re.fullmatch(r"[\w./-]+\.\w+|(?i:makefile|dockerfile|pkgbuild|readme|license|justfile)", file) or here and " " not in file:
            return does("who", file)
    if _bag("ahead", words) and (re.search(r"push|\bgit\b|branch|commit|main|remote", n) or {"ahead", "behind"} <= set(words) or here) and not _asked(n, r"(?:git )?(?:push|pull)(?: (?:it|this|that))?", r"(?:how|gimana|bagaimana|what is|apa itu) .*"):
        return does("ahead")
    if _asked(bare, rf"{TELL}(?:{LAST} |current )?(?:git )?tags?(?: terakhir| terbaru)?", r"tag (?:git )?(?:terakhir|terbaru)(?: apa)?") and re.search(rf"{LAST}|terakhir|terbaru|git", n):
        return does("tag")
    if _asked(bare, rf"{TELL}(?:git )?(?:remote|origin)(?:nya)?(?: (?:url|address|git))?(?: (?:apa|ke mana|di mana))?", r"where does (?:this|it) push to|(?:where is|di mana) (?:this |the )?(?:repo|repository)(?: hosted|nya| ini)?|di mana") and (here or re.search(r"\bgit\b|repo|remote url|push", n)):
        return does("remote")

    # The commands of the project
    for what, pattern in DO.items():
        if _asked(n, pattern) or here and _asked(bare, pattern):
            return does(what)
    if _asked(n, r"(?:what|which) (?:commands|scripts|targets|tasks) (?:are there|can i run|does (?:this|the) (?:project|makefile|package\.json) have|does it have)(?: in (?:this|the) project)?", r"what can i run (?:in this project|here)", r"(?:script|perintah|target)(?:nya)? (?:apa|apa saja|apa aja)(?: yang)?(?: (?:ada|bisa (?:saya )?jalankan|bisa dijalankan))? di (?:proyek|projek|project|repo|makefile|package\.json)(?: ini)?",
              r"(?:list|show|daftar|lihat) (?:the |my )?(?:npm scripts|make targets|scripts in package\.json|target make|script npm)", r"apa (?:saja )?yang bisa (?:di|saya )?jalankan di (?:proyek|projek) ini"):
        return does("scripts")

    # Its files and its code
    if _asked(n, rf"(?:what|which) version is (?:this|the) (?:project|package|crate|repo)(?: at| on)?", rf"(?:what(?:'s| is) )?(?:the )?(?:version|versi) (?:of |number of )?(?:this |the |my )?(?:project|proyek|projek|package|crate)(?: ini)?(?: berapa)?", r"(?:proyek|projek|project) ini versi (?:berapa|ke berapa)"):
        return does("version")
    if _asked(bare, rf"{TELL}(?:dependencies|deps|libraries|dependensi|dependency|pustaka|library|depedensi)(?:nya)?(?: (?:apa|apa saja|apa aja|yang dipakai|are used|are there|does it (?:have|use)))*") and here or _asked(n, r"(?:what|which) (?:dependencies|libraries|packages) does (?:this|the|my) (?:project|repo|code) (?:have|use|need)", r"(?:proyek|projek|project) ini (?:pakai|pake|butuh|memakai) (?:library|pustaka|dependensi|paket) apa"):
        return does("dependencies")
    if re.search(r"\b(?:todos?|fixmes?|to-dos?)\b", n) and (here or "TODO" in raw or "fixme" in n) and _asked(bare, rf"(?:{TELL}|find |search for |cari |carikan |how many |ada berapa |berapa |ada |are there |any )*(?:the |any |all |semua |my |open )*(?:todos?|fixmes?|to-dos?)(?: (?:and|dan|or) (?:fixmes?|todos?))?(?:nya)?(?: (?:list|comments?|apa|saja|aja|are there|are left|left|notes|is there|komentar))*", r"daftar (?:todo|fixme)(?:nya)?") and not re.search(r"\bmy to-?do", n):
        return does("todo")
    if _asked(bare, rf"{TELL}(?:(?P<k>\d+) )?(?:biggest|largest|longest) (?:\d+ )?(?:source |code )?files?(?: here| are there)?", r"(?:lihat |cari |tampilkan |apa )?(?:\d+ )?(?:file|berkas)(?: apa)?(?: yang)? (?:paling besar|terbesar|terpanjang|paling panjang)(?: (?:apa|di sini|apa saja))*") and (here or re.search(r"\bhere\b|di sini|source|code|kode", n)):
        return does("biggest")
    if _asked(n, rf"(?:how many|count(?: the)?|berapa(?: banyak| jumlah)?|hitung|jumlah) (?:lines|baris)(?: of)?(?: source)? (?:code|kode)(?:nya)?(?: (?:are there|are|is|does (?:this|it|the (?:project|repo)) have|per language|per bahasa|ada|do i have|saya|proyek ini|di sini|here|yang ada))*(?: {HERE}{CODE}| in this project| di proyek ini)?", rf"{TELL}lines of code(?: (?:per|by|for each) language)?(?: (?:in|of) {HERE}{CODE})?", r"how (?:big|large) is (?:this|the|my) (?:project|codebase|repo)", r"(?:seberapa|berapa) besar (?:proyek|projek|repo|project)(?: ini|nya)", r"baris kode(?:nya)?(?: per bahasa)?(?: berapa)?(?: di proyek ini)?", r"(?:how many|berapa) (?:source )?(?:files|file|berkas) (?:are )?(?:there )?(?:in|di) (?:this |the )?(?:project|repo|proyek|projek)(?: ini)?"):
        return does("lines")
    for what, pattern in (("defined", rf"(?:where|di ?mana|dimana)(?: (?:is|are|was|the|letak|lokasi|definisi|did i|do i|do we))* (?:the )?(?P<k>{KINDS_OF_NAME} )?(?P<x>[\w.$:()-]+?)(?: {KINDS_OF_NAME})?(?: (?:is|itu))? (?P<v>defined?|declared?|implemented|didefinisikan|dideklarasikan|dibuat|didefinisiin)|(?:find|show me|show|cari|carikan|lihat|go to|ke) (?:the )?(?P<v2>definition|declaration|implementation|definisi|deklarasi)(?:nya)? (?:of |for |dari )?(?:the )?(?P<k2>{KINDS_OF_NAME} )?(?P<x2>[\w.$:()-]+)|(?:where is|di ?mana) (?:the )?(?P<k3>{KINDS_OF_NAME}) (?P<x3>[\w.$:()-]+)"),
                          ("used", rf"(?:where|di ?mana(?: saja| aja)?|dimana)(?: (?:is|are|was|the|do i|do we|did i|saja))* (?:the )?(?P<k>{KINDS_OF_NAME} )?(?P<x>[\w.$:()-]+?)(?: {KINDS_OF_NAME})? (?P<v>used?|called?|imported?|referenced|dipakai|dipanggil|digunakan|diimpor|dipake)|(?:the )?(?P<k3>{KINDS_OF_NAME} )?(?P<x3>[\w.$:()-]+) (?P<v3>dipakai|dipanggil|digunakan|dipake|diimpor) di ?mana(?: saja| aja)?|(?:find|show me|show|list|cari|carikan)(?: (?:all|the|semua))* (?P<v2>usages?|uses|references|callers|calls|pemakaian|penggunaan|pemanggilan) (?:of |for |to |dari )?(?:the )?(?P<k2>{KINDS_OF_NAME} )?(?P<x2>[\w.$:()-]+)|who (?:calls|uses) (?:the )?(?P<k4>{KINDS_OF_NAME} )?(?P<x4>[\w.$:()-]+)")):
        text = re.sub(r"\s+", " ", raw).strip().rstrip("?!. ")
        m = re.fullmatch("(?i)" + pattern, text[:len(text) - len(here[0])] if here else text)
        if m:
            g = m.groupdict()
            name, kind = next(v for k, v in g.items() if k[0] == "x" and v), next((v for k, v in g.items() if k[0] == "k" and v), None)
            # "Where is paprika used?" is about cooking: a word has to look like code, or the sentence has to say so.
            verb = next((v for k, v in g.items() if k[0] == "v" and v), "").lower()
            sure = bool(here or kind and verb or LIKE_CODE.fullmatch(name)) or verb in ("defined", "declared", "didefinisikan", "dideklarasikan")
            if sure and name.lower() not in asks.SMALL and not re.fullmatch(KINDS_OF_NAME, name.lower()):
                return does(what, name.replace("()", ""))
    m = _with_case(rf"(?:search|grep|look|scan|cari|carikan|cariin|telusuri|find)(?: (?:in|through|di|dalam))?(?: {HERE}(?:{CODE}))(?: (?:for|untuk|tentang))? (?P<x>.+)|(?:search|grep|look|find|cari|carikan|cariin|telusuri)(?: (?:for|all|semua|the text|teks|kata|tulisan))* (?P<y>.+?) (?:in|di|dalam|inside) {HERE}(?:{CODE})(?: (?:ini|saya))*|(?:grep|rg)(?: for)? (?P<z>.+)", raw)
    if m and (m["z"] or not re.search(r"(?i)\b(?:folder|directory)\b", raw)):
        found = (m["x"] or m["y"] or m["z"]).strip().strip("\"“”'`")
        if not re.search(r"(?i)^(?:todos?|a |an |ideas?|bugs?|error|errors|the bug|manager|ide\b)", found) and len(found) > 1:
            return does("search", found)
    return None


# ---- The machine

OPENED = r"(?:open|listening|in use|used|taken|free|available|occupied|busy|blocked|dipakai|dipake|digunakan|kepakai|terpakai|kosong|bebas|terbuka|aktif|nyala)"


def _machine(n, raw):
    does = lambda what, about="", more="": ("machine", {"what": what, **({"about": about} if about else {}), **({"more": more} if more else {})})
    m = _asked(n, r"(?:what|which|who)(?:'s| is)?(?: (?:process|program|app|service|thing))?(?:'s| is)?(?: (?:currently|listening|running|using|uses|use|on|occupying|blocking|has|holds|taking|listens))+(?: (?:on|up))?(?: the)?(?: tcp| udp)? ?port (?P<p>\d+)", r"(?:what(?:'s| is)|check|cek|lihat) (?:on |di )?port (?P<p>\d+)(?: (?:doing|now))?",
               rf"(?:(?:check|cek|lihat|periksa) (?:dong |if |whether |apakah )?)?(?:is |apakah |apa )?(?:anything |something |ada yang )?(?:(?:listening|running|jalan|pakai|pake) (?:on |di )?)?(?:the )?(?:port )(?P<p>\d+)(?: (?:lagi|sedang|sudah|udah|already|still|masih|itu|is))*(?: {OPENED})?(?: (?:or|atau) {OPENED})?(?: (?:siapa|apa|oleh|sama|proses|program|aplikasi|belum|by|what|who|anything|tidak))*",
               r"(?:apa|siapa|proses|program|aplikasi|proses apa|program apa|aplikasi apa|ada)(?: yang)?(?: (?:lagi|sedang|sudah))*(?: (?:pakai|pake|memakai|menggunakan|makai|jalan di|berjalan di|ada di|mendengarkan(?: di)?|buka|nempel di))(?: di)? port (?P<p>\d+)", r"(?:anything|something) (?:running |listening )?on port (?P<p>\d+)")
    if m and 0 < int(m["p"]) < 65536 and not re.fullmatch(r"(?:what(?:'s| is) |apa (?:itu )?)?port \d+", n):
        return does("port", m["p"])
    if _asked(n, r"(?:which|what|list|show|show me|check)(?: (?:the|all|my|is|are))* (?:open |listening |used )?(?:tcp |network )?ports?(?: (?:are|is|that are|being))*(?: (?:open|listening|in use|used))?(?: on (?:this|my) (?:computer|machine|laptop))?", r"(?:daftar |lihat |cek |ada )?port(?: (?:apa|saja|aja|mana|yang|lagi|sedang|sudah))*(?: (?:terbuka|dipakai|aktif|kebuka|dipake|digunakan))(?: di (?:laptop|komputer)(?: ini)?)?", r"what(?:'s| is) listening(?: on my (?:computer|machine))?") and re.search(r"open|listening|in use|used|terbuka|dipakai|aktif|kebuka|dipake|digunakan", n):
        return does("ports")
    words = asks.bag(n)
    of = "memory" if {"memory", "ram", "memori", "ramku", "ramnya"} & set(words) else "cpu" if {"cpu", "processor", "prosesor", "cpuku", "cpunya"} & set(words) else ""
    if of and {"most", "paling", "top", "eating", "hogging", "hog", "boros", "makan", "terbanyak", "tertinggi", "heaviest"} & set(words) and all(w in asks.SMALL or w in set(
            "memory ram memori ramku ramnya cpu processor prosesor cpuku cpunya most paling top eating hogging hog boros makan terbanyak tertinggi heaviest process processes proses prosesnya program programs app apps aplikasi aplikasinya uses using use used takes taking up all banyak memakai pakai pake makan menggunakan usage pemakaian consumer consumers by yang besar".split()) for w in words) and not re.match(r"how (?:much|many)", n):
        return does("top", of)
    unit = rf"(?P<u>{NAME})"
    clean = lambda u: UNITS.get(u.lower(), u)
    m = _with_case(rf"(?:what(?:'s| is) |show me |show )?(?:the )?(?:status|state)(?:nya)? (?:of |dari )?(?:the )?(?:service |layanan ){unit}|(?:what(?:'s| is) |show me |show )?(?:the )?(?:status|state) (?:of )(?:the )?(?P<u2>{NAME}) (?:service|daemon)|(?:cek |check |lihat )?(?:status )?(?:layanan|service) (?P<u3>{DAEMONS}|{NAME}(?= (?:jalan|aktif|berjalan|running|statusnya)\b))(?: (?:jalan|aktif|berjalan|nyala|hidup|running|gimana|bagaimana|statusnya|mati))?(?: (?:apa|nggak|tidak|ga|gak))*|"
                   rf"(?:is|apakah) (?:the )?(?P<u4>{NAME}) (?:service|daemon) (?:running|active|up|enabled|on|jalan|aktif)|(?:is|apakah) (?:the )?(?:service |layanan )(?P<u5>{NAME}) (?:running|active|up|enabled|on|jalan|aktif|berjalan|nyala)|(?:is |apakah |apa )?(?:the )?(?P<u6>{DAEMONS})(?:nya)?(?: (?:lagi|sedang|sudah|udah|masih|already|still))*(?: (?:running|active|up|jalan|aktif|berjalan|hidup))(?: (?:nggak|gak|ga|tidak|belum|atau tidak))*", raw)
    if m:
        u = next(v for v in m.groupdict().values() if v)
        if u.lower() not in NO_NAME and not (m["u6"] and u.lower() == "bluetooth" and not re.search("service|layanan", n)) and u.lower() not in NO_SERVICE:
            return does("service", clean(u))
    if _asked(n, r"(?:which |what |are there |any |list |show |the |have |did )*(?:failed|failing|broken|crashed) (?:system )?(?:services|units|service)(?: (?:are there|do i have))?", r"(?:which|what|did any|have any|are any) (?:system )?(?:services|units)(?: (?:have|are|has))? (?:failed|failing|fail|broken)", r"(?:layanan|service)(?: (?:apa|mana|saja|aja))*(?: yang)? (?:gagal|mati|rusak|error)(?: (?:apa|apa saja))?", r"(?:ada )(?:layanan|service)(?: yang)? (?:gagal|error|rusak)(?: (?:nggak|tidak))?"):
        return does("failed")
    err = r"(?:errors?|error messages?|kesalahan|eror)(?:nya)?"
    m = _with_case(rf"(?:{TELL}|ada |any |are there |why did |cari )*(?:{LAST} )?(?:\d+ )?{err}(?: (?:terakhir|terbaru|apa|apa saja|are|is|were|there))*(?: (?:in|from|of|for|di|dari|pada))? (?:the )?(?:(?:system(?:d)? )?(?:journal|logs?|jurnal)(?: (?:sistem|system))?)(?:nya)?(?: (?:of|for|from|dari|untuk|layanan|service|the))*(?: (?P<u>{NAME}))?(?: (?:service|log))?|"
                   rf"(?:{TELL}|ada |any )*(?:{LAST} )?{err}(?: (?:terakhir|terbaru|apa))*(?: (?:in|from|of|for|di|dari|pada))? (?:the )?(?:(?:service|layanan) (?P<u2>{NAME})|(?P<u3>{NAME}) (?:service|log|logs|journal))|why (?:did|does|is|has) (?:the )?(?P<u4>{NAME}) service (?:fail(?:ed|ing)?|crash(?:ed|ing)?|stop(?:ped)?|not (?:start|running|work)(?:ing)?)|kenapa (?:layanan|service) (?P<u5>{NAME}) (?:gagal|mati|error|nggak jalan|tidak jalan|gak jalan)|(?:log|jurnal) error(?: (?:sistem|system|terakhir))?(?: (?P<u6>{NAME}))?", raw)
    if m:
        u = next((v for v in m.groupdict().values() if v), "")
        if u.lower() not in NO_SERVICE:
            return does("errors", clean(u) if u.lower() not in ("sistem", "system", "terakhir", "service") else "")
    m = _with_case(r"(?:how (?:big|large) is|what(?:'s| is) the size of|how much (?:disk )?(?:space|disk) (?:does|is)|(?:disk )?size of|ukuran|berapa ukuran|(?:seberapa|berapa) besar(?:nya)?|besar)(?: (?:the|my|this))* (?:(?:folder|directory|direktori|dir) (?P<f>[\w ./~-]+?)|(?P<g>[\w ./~-]+?) (?:folder|directory)|(?P<h>[~/][\w./ -]*)|(?P<i>downloads?|documents?|pictures|unduhan|dokumen))(?: (?:use|using|take|take up|taking|berapa|itu|ini|saya|have))*", raw)
    if m and next(filter(None, m.groups())).lower() not in ("the", "a", "this") or _asked(n, r"how (?:big|large) is this (?:folder|directory)", r"(?:berapa|seberapa) (?:besar|ukuran) folder ini|ukuran folder ini(?: berapa)?"):
        name = next(filter(None, m.groups())) if m else ""
        return does("folder", "" if name.lower() in ("ini", "this") else name)
    m = _with_case(r"(?:what|which folders?|which files?)(?:'s| is)? (?:takes?|taking|uses?|using|eats?|eating)(?: up)?(?: all)?(?: the)? (?:most )?(?:disk )?(?:space|room|storage)(?: (?:in|on) (?:the |my )?(?P<f>[\w ./~-]+?)(?: folder)?)?|(?:apa|folder apa|folder mana|file apa)(?: yang)?(?: paling)?(?: (?:banyak|boros))? (?:makan|menghabiskan|pakai|memakai|ngabisin) (?:tempat|ruang|disk|penyimpanan|storage)(?: (?:paling banyak|terbanyak))?(?: di (?:folder )?(?P<g>[\w ./~-]+?))?", raw)
    if m:
        name = m["f"] or m["g"] or "~"
        return does("largest", "~" if re.fullmatch(r"(?i)(?:this |my )?(?:disk|laptop|computer|mac|komputer|laptop ini|sini|home|drive|laptop saya|laptopku|ssd)", name) else name)
    m = _asked(n, rf"(?:what|which) version of (?:the )?(?P<t>{TOOL}|[\w.+-]+) (?:do i have|is installed|am i (?:using|running|on)|is (?:this|here|running)|have i got|is on (?:this|my) (?:computer|laptop|machine))(?: installed)?", rf"(?:what|which) version of (?P<t>{TOOL})(?: is it)?", rf"(?:what(?:'s| is) )?(?:my |the )?(?:installed )?(?P<t>{TOOL}) version", rf"(?:what|which) (?P<t>{TOOL}) version (?:do i have|is installed|is this|am i (?:using|on|running))",
               rf"(?:berapa )?versi (?P<t>{TOOL})(?:nya)?(?: (?:saya|berapa|yang (?:terpasang|terinstal|terinstall|saya pakai|dipakai|ada)|di (?:sini|laptop ini|komputer ini)|apa|ku))*", r"versi (?P<t>[\w.+-]+) yang (?:terpasang|terinstal|terinstall)(?: berapa| apa)?", rf"(?P<t>{TOOL})(?:nya)? (?:versi|version) (?:berapa|apa)(?: (?:ini|di sini|yang terpasang))?")
    if m and m["t"] not in NO_NAME:
        return does("version", m["t"])
    if _asked(n, r"(?:what(?:'s| is) )?(?:the |my )?(?:linux )?kernel(?: version)?|(?:what|which) (?:linux )?kernel(?: version)? (?:is this|am i (?:using|running|on)|do i have|is running)|versi kernel(?:nya)?(?: berapa)?|kernel(?:nya)? versi berapa") and re.search(r"version|versi|which|what kernel|my", n):
        return does("kernel")
    if _asked(n, r"uptime|(?:what(?:'s| is) )?(?:the |my )?uptime", r"how long (?:has|have|is) (?:this |the |my )?(?:computer|laptop|machine|mac|system|pc|it) been (?:on|up|running)(?: for)?", r"(?:sudah |udah )?berapa lama (?:laptop|komputer|sistem)(?:nya| ini| saya| ku)? (?:sudah |udah )?(?:nyala|menyala|hidup|aktif)", r"(?:laptop|komputer)(?:nya| ini| saya)? (?:sudah |udah )?(?:nyala|hidup|menyala) berapa lama"):
        return does("uptime")
    if _asked(n, r"(?:what(?:'s| is) )?(?:my |the |this computer's |local |our )*ip(?: address)?(?: (?:of (?:this|my) (?:computer|laptop|machine)))?", r"(?:berapa |apa )?(?:alamat )?ip(?:nya)?(?: (?:address|saya|ku|laptop|laptop ini|laptop saya|komputer ini|lokal|berapa|ini))+", r"(?:alamat ip|ip address)(?: (?:saya|ku|berapa|laptop ini))*") and not re.fullmatch(r"(?:what(?:'s| is) |the )?ip(?: address)?|what is the ip", n):
        return does("address")
    m = _with_case(rf"(?:what|which) package (?:owns|provides|owned|(?:has|contains|ships|installed|includes)(?= (?:the )?(?:file |command |program |binary |[/~])))(?: the)?(?: (?:file|command|program|binary))? (?P<p>[\w/~.+-]+)|(?:what|which) package (?:does|is)(?: the)?(?: (?:file|command|program))? (?P<p2>[\w/~.+-]+) (?:belong to|from|come from|in|part of)|who owns the (?:file|command) (?P<p3>[\w/~.+-]+)|(?:paket (?:apa|mana)|siapa)(?: yang)? (?:punya|memiliki|berisi|menyediakan|memuat|pemilik|mempunyai)(?: (?:file|berkas|perintah|program|command))? (?P<p4>[\w/~.+-]+)|(?:(?:file|berkas|perintah|program|command) )?(?P<p5>[\w/~.+-]+) (?:itu )?(?:dari|milik|punya|berasal dari|masuk) paket (?:apa|mana)", raw)
    if m and (not m["p4"] or re.search(r"paket|file|berkas|perintah|program", n)) and not (m["p3"] and "/" not in m["p3"] and "file" in n):
        return does("owner", next(filter(None, m.groups())))
    m = _with_case(r"(?:is|do i have|have i got) (?:the )?(?:(?:package|program|command|tool) )?(?P<p>[\w.+-]+) (?:already |currently )?installed(?: (?:here|on (?:this|my) (?:computer|laptop|machine)))?|(?:apakah |apa )?(?:(?:paket|program|aplikasi) )?(?P<p2>[\w.+-]+) (?:sudah |udah |telah )*(?:ter-?install?|di-?install?|terpasang|ke-?install?)(?: (?:belum|nggak|tidak|gak|ga|apa belum|di (?:sini|laptop ini|komputer ini)))*|(?:apakah )?(?:saya |aku )?(?:sudah|udah) install? (?P<p3>[\w.+-]+)(?: belum)?", raw)
    if m and next(filter(None, m.groups())).lower() not in NO_NAME | asks.SMALL:
        return does("installed", next(filter(None, m.groups())))
    m = _with_case(r"(?:what(?:'s| is)|what does|info(?:rmation)?(?: (?:about|on|for))?|tell me about|describe|explain)(?: the)?(?: arch| pacman)? package (?P<p>[\w.+-]+)(?: (?:do|for|about))*|(?:apa itu |jelaskan |info(?:rmasi)? (?:tentang )?)paket (?:pacman |arch )?(?P<p3>[\w.+-]+)|paket (?P<p4>[\w.+-]+) (?:itu )?(?:untuk apa|buat apa|isinya apa|gunanya apa)", raw)
    if m and next(filter(None, m.groups())).lower() not in NO_NAME | asks.SMALL:
        return does("package", next(filter(None, m.groups())))
    m = _with_case(rf"(?:where(?:'s| is)|di ?mana|what(?:'s| is) the path (?:of|to)|path (?:of|dari)|lokasi)(?: the)? (?:program|command|binary|executable|perintah) (?P<p>[\w.+-]+)(?: (?:installed|terpasang|berada))?|(?:where(?:'s| is)) (?P<p2>{TOOL}) installed|di ?mana (?P<p3>{TOOL}) (?:terpasang|terinstall?|diinstall?)|which (?P<p4>python|python3|node|git|java|gcc|cargo|go|ruby|rustc|npm)(?: (?:do i use|am i using|is used|is this))?", raw)
    if m and next(filter(None, m.groups())).lower() not in NO_NAME | asks.SMALL:
        return does("path", next(filter(None, m.groups())))
    return None


# ---- Conversions

BASES = {"hex": 16, "hexadecimal": 16, "heksa": 16, "heksadesimal": 16, "binary": 2, "biner": 2, "decimal": 10, "desimal": 10, "octal": 8, "oktal": 8}
BASE = "|".join(sorted(BASES, key=len, reverse=True))
CODES = {"base64": "base64", "base 64": "base64", "base-64": "base64", "url": "url", "percent": "url", "html": "html"}
ENC = r"(?:base[ -]?64|url|html|percent)"
HASH = r"(?:md5|sha-? ?(?:1|224|256|384|512))"
STYLES = {"snake": "snake", "camel": "camel", "kebab": "kebab", "dash": "kebab", "pascal": "pascal", "constant": "constant", "screaming snake": "constant", "upper": "upper", "lower": "lower", "title": "title", "huruf besar": "upper", "huruf kapital": "upper", "kapital": "upper", "huruf kecil": "lower"}
STYLE = r"(?:(?:screaming snake|snake|camel|kebab|dash|pascal|constant|upper|lower|title)[ _-]?case|huruf besar|huruf kapital|kapital|huruf kecil)(?: semua)?"
TURN = r"(?:convert|change|turn|make|transform|write|rewrite|ubah|ubahkan|konversi|konversikan|jadikan|tulis)"
INTO = r"(?:to|into|in|as|ke|jadi|menjadi|dalam|ke dalam|sebagai)"
VERSION = r"v?\d+(?:\.\d+){1,3}(?:-[0-9a-z.-]+)?(?:\+[0-9a-z.-]+)?"
COLOUR = r"#(?:[0-9a-f]{6}|[0-9a-f]{3})|(?:rgb|hsl)a? ?\(? ?\d{1,3}%? *,? *\d{1,3}%? *,? *\d{1,3}%? ?\)?"
CRON = r"@(?:hourly|daily|midnight|weekly|monthly|yearly|annually|reboot)|(?:(?:[\d*][\d*/,-]*|(?:mon|tue|wed|thu|fri|sat|sun|jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z,-]*) +){4}(?:[\d*][\d*/,-]*|(?:mon|tue|wed|thu|fri|sat|sun)[a-z,-]*)"
SIZE = {"b": 1, "byte": 1, "bytes": 1, "bita": 1, "kb": 1000, "kilobyte": 1000, "kilobytes": 1000, "mb": 10 ** 6, "megabyte": 10 ** 6, "megabytes": 10 ** 6, "gb": 10 ** 9, "gigabyte": 10 ** 9, "gigabytes": 10 ** 9, "tb": 10 ** 12, "terabyte": 10 ** 12, "terabytes": 10 ** 12,
        "kib": 1024, "kibibyte": 1024, "kibibytes": 1024, "mib": 1024 ** 2, "mebibyte": 1024 ** 2, "mebibytes": 1024 ** 2, "gib": 1024 ** 3, "gibibyte": 1024 ** 3, "gibibytes": 1024 ** 3, "tib": 1024 ** 4, "tebibyte": 1024 ** 4, "tebibytes": 1024 ** 4}
SIZED = {"b": "bytes", "byte": "bytes", "bytes": "bytes", "kilobyte": "kB", "megabyte": "MB", "gigabyte": "GB", "terabyte": "TB", "kibibyte": "KiB", "mebibyte": "MiB", "gibibyte": "GiB", "tebibyte": "TiB", "kb": "kB", "mb": "MB", "gb": "GB", "tb": "TB", "kib": "KiB", "mib": "MiB", "gib": "GiB", "tib": "TiB"}
SIZES = "|".join(sorted(SIZE, key=len, reverse=True))
PORTS = {"ssh": 22, "sftp": 22, "ftp": 21, "telnet": 23, "smtp": 25, "dns": 53, "http": 80, "https": 443, "pop3": 110, "ntp": 123, "imap": 143, "ldap": 389, "imaps": 993, "mqtt": 1883, "mysql": 3306, "mariadb": 3306, "rdp": 3389, "postgresql": 5432, "postgres": 5432, "amqp": 5672,
         "rabbitmq": 5672, "vnc": 5900, "redis": 6379, "valkey": 6379, "kafka": 9092, "elasticsearch": 9200, "memcached": 11211, "ollama": 11434, "mongodb": 27017, "mongo": 27017, "cups": 631, "vite": 5173, "flask": 5000, "django": 8000, "jupyter": 8888, "prometheus": 9090, "grafana": 3000,
         "rails": 3000, "next.js": 3000, "nextjs": 3000, "minio": 9000, "angular": 4200, "llama.cpp": 8080, "tomcat": 8080, "kubernetes": 6443, "wireguard": 51820}
PORT = "|".join(sorted(map(re.escape, PORTS), key=len, reverse=True))
CHARACTERS = {"space": " ", "spasi": " ", "newline": "\n", "line feed": "\n", "tab": "\t", "escape": "\x1b", "null": "\0", "carriage return": "\r", "enter": "\r", "backspace": "\b"}


def _text(words):
    """Where the text comes from: ("clipboard" or "selection" or "text" or "file", the text itself)."""
    words = words.strip()
    quoted = re.fullmatch(r"([\"'`“‘«])(.*)[\"'`”’»]", words, re.S)
    if quoted:
        return "text", quoted[2]
    if re.fullmatch(rf"(?i){CLIP}|(?:this|these|ini)(?: {KINDS_OF_TEXT[:-1]})?", words):
        return "clipboard", ""
    if re.fullmatch(rf"(?i){MARKED}", words):
        return "selection", ""
    if re.fullmatch(r"(?i)(?:it|that|them|itu|those)", words):       # what was spoken of before: the language model may know
        return "text", ""
    return "text", re.sub(r"(?i)^(?:the )?(?:text|string|word|words|teks|kata|tulisan|phrase)[:,]? (?=\S)", "", words)


def _convert(n, raw, now):
    line = re.sub(r"\s+", " ", raw).strip()
    line = re.sub(r"(?<![\"'”])[?!.]+$", "", line).strip()       # the full stop of the sentence, unless the text is in quotation marks
    exact = lambda pattern: compiled("(?i)" + pattern).fullmatch(line)

    def does(how, source="", text="", more=""):
        return "convert", {"how": how, **({"source": source} if source else {}), **({"text": text} if text else {}), **({"more": more} if more else {})}

    def of(how, words, more=""):
        source, text = _text(words)
        return does(how, source, text, more) if source != "text" or text else None

    # Text
    words = asks.bag(n)
    if {"json", "jsonnya"} & set(words) and {"format", "formatted", "pretty", "pretty-print", "prettyprint", "beautify", "prettify", "rapikan", "rapiin", "rapihin", "indent", "validate", "valid", "check", "cek", "periksa", "validasi", "minify", "compress", "kompres", "correct", "benar", "betul", "sah", "compact", "line", "baris"} & set(words) and all(
            w in asks.SMALL or w in set("json jsonnya format formatted pretty pretty-print prettyprint print beautify prettify rapikan rapiin rapihin indent validate valid check cek periksa validasi minify compress kompres correct benar betul sah compact clipboard copied copy salin selected selection text teks dipilih pilih dari make buat jadi satu 1 baris one single line if whether from into biar supaya agar apakah yang papan klip bagus".split()) for w in words):
        how = "json minify" if re.search(r"minify|compress|kompres|compact|(?:one|single|satu|1) (?:line|baris)", n) else "json" if re.search(r"format(?!ted)|pretty|prettify|beautify|rapi|indent", n) else "json valid"
        return does(how, "selection" if re.search(r"select|pilih", n) else "clipboard")
    if re.search(r"\bjwt\b|json web token|\beyj[\w-]+\.", n) and (re.search(r"\b(?:decode|dekode|read|baca|open|buka|isi|in|inspect|parse|show|lihat|expire[sd]?|kedaluwarsa|says?)\b", n)):
        token = re.search(r"\beyJ[\w-]+\.[\w-]+\.[\w-]*", raw)
        if token or exact(rf"(?:{ASK} |decode |dekode |read |baca |open |buka |inspect |parse |isi |inside |in |is |are |when |does |expires? )*(?:the |this |my |that )?(?:payload |isi |contents? )*(?:of |dari )?(?:the |this |my )?(?:jwt|json web token|token jwt|jwt token)(?:nya)?(?: (?:expires?|ini|isinya apa|apa))*(?: (?:(?:in|from|on|di|dari|pada) )?(?:the |my )?(?:{CLIP}|clipboard))?"):
            return does("jwt", "text" if token else "clipboard", token[0] if token else "")
    m = exact(rf"(?:decode|dekode|unescape)(?: (?:the|this|that))? (?P<e>{ENC})(?:[ -](?:encoded|encoding))?(?: (?:string|text|teks|value|nilai))?(?: (?P<t>.+?))?|(?:decode|dekode|unescape) (?P<t2>.+?) (?:from|as|dari|sebagai) (?P<e2>{ENC})|(?P<e3>{ENC})[ -]?(?:decode|dekode|unescape) (?P<t3>.+)|{TURN} (?P<t4>.+?) (?:from|dari) (?P<e4>{ENC})(?: (?:to|ke) (?:plain )?(?:text|teks))?")
    if m:
        kind = CODES[next(m[k] for k in ("e", "e2", "e3", "e4") if m[k]).lower().replace(" ", "").replace("-", "")]
        return of("decode", re.sub(r"(?i)^(?:in|from|di|dari|of) (?=(?:the |my )?clipboard)", "", next((m[k] for k in ("t", "t2", "t3", "t4") if m[k]), "this")), kind)
    m = exact(rf"(?:encode|enkode|enkodekan|escape) (?P<t>.+?) (?:to|as|in|into|with|for|ke|jadi|dengan|pakai|dalam|using|sebagai) (?:an? )?(?P<e>{ENC})(?: encoding)?|(?P<e2>{ENC})[ -]?(?:encode|enkode|escape) (?P<t2>.+)|(?:what(?:'s| is) |apa |berapa )?(?:the )?(?P<e3>base[ -]?64)(?: encoding)? (?:of|for|dari|untuk) (?P<t3>.+)|{TURN} (?P<t4>.+?) {INTO} (?P<e4>base[ -]?64)")
    if m:
        return of("encode", next(m[k] for k in ("t", "t2", "t3", "t4") if m[k]), CODES[next(m[k] for k in ("e", "e2", "e3", "e4") if m[k]).lower().replace(" ", "").replace("-", "")])
    m = exact(rf"(?:what(?:'s| is) |give me |calculate |compute |show me |get |hitung |buat |buatkan |apa |berapa )*(?:the )?(?P<h>{HASH})(?:[ -]?(?:hash|sum|checksum|digest))?(?:nya)? (?:of|for|dari|untuk) (?P<t>.+)|(?:hash|hashing) (?P<t2>.+?) (?:with|using|as|to|in|dengan|pakai|pake|ke|jadi) (?P<h2>{HASH})|(?P<h3>{HASH}) ?(?:hash|sum|checksum) (?P<t3>.+)|(?:what(?:'s| is) |calculate |compute |hitung |berapa )?(?:the )?(?:hash|checksum)(?:nya)? (?:of|dari|for) (?P<t4>(?:the )?(?:file|berkas) .+|{CLIP})")
    if m:
        name = re.sub(r"[ -]", "", next((m[k] for k in ("h", "h2", "h3") if m[k]), "sha256").lower())
        target = next(m[k] for k in ("t", "t2", "t3", "t4") if m[k]).strip()
        file = re.fullmatch(r"(?i)(?:the |my )?(?:file|berkas) (?:called |named |bernama )?(.+)|(?:the )?(\S+\.\w{1,5}) file|([~/][\w./~ -]*)", target)
        return does("hash", "file", next(filter(None, file.groups())).strip("\"'“”"), name) if file else of("hash", target, name)
    m = exact(rf"{TURN} (?P<t>.+?) {INTO} (?:an? )?(?P<s>{STYLE})|(?:what(?:'s| is) )?(?:the )?(?P<s2>(?:screaming snake|snake|camel|kebab|pascal)[ _-]?case|uppercase|lowercase|huruf besar|huruf kecil) (?:of|for|dari|untuk) (?P<t2>.+)|(?P<s3>upper|lower|title)[ -]?case (?P<t3>{CLIP}|{MARKED}|[\"'“].+)")
    if m:
        style = re.sub(r"[ _-]?case$| semua$", "", re.sub(r" semua$", "", next(m[k] for k in ("s", "s2", "s3") if m[k]).lower()))
        return of("case", next(m[k] for k in ("t", "t2", "t3") if m[k]), STYLES[style])
    counted = r"(?P<k>words?|lines?|characters?|chars?|letters?|kata|baris|karakter|huruf)"
    m = exact(rf"(?:how many|count(?: the)?|number of|berapa(?: banyak| jumlah)?|hitung(?: jumlah)?|jumlah(?: dan)?) {counted}(?: (?:and|dan) (?:words|lines|characters|kata|baris|karakter))*(?: (?:are|is|there|ada|yang|does|do))*(?: (?:in|on|of|di|pada|dalam|dari))? (?P<t>{CLIP}|{MARKED}|[\"'“].+)(?: (?:have|has|contain))?|(?:how many|berapa(?: banyak)?) (?P<k2>words|lines|characters|letters|kata|baris|karakter|huruf) (?:did i (?:just )?copy|have i copied|yang (?:tadi |baru )?(?:saya |aku )?(?:salin|copy))")
    if m:
        return of("count", m["t"] or "this", {"w": "words", "k": "words", "l": "lines", "b": "lines"}.get((m["k"] or m["k2"])[0].lower() if not (m["k"] or m["k2"]).lower().startswith(("kar", "let")) else "", "characters"))
    m = exact(rf"(?:sort|urutkan|urutin)(?: (?:the|all|semua))*(?: (?:lines|baris|list|daftar|barisnya))?(?: (?:in|of|from|on|di|dari|pada))? (?P<t>{CLIP}|{MARKED})(?: (?:alphabetically|sesuai abjad|menurut abjad|by name|a to z))?")
    if m:
        return of("sort", m["t"])
    m = exact(rf"(?:remove|delete|drop|get rid of|hapus|buang|hilangkan)(?: (?:the|all|any|semua))*(?: (?:duplicates?|duplicate lines|duplicated lines|double lines|repeated lines|baris (?:yang )?(?:ganda|dobel|duplikat|sama|kembar)|duplikat|duplikatnya))(?: (?:in|of|from|on|di|dari|pada))? (?P<t>{CLIP}|{MARKED})|(?:{ASK} )?(?:the )?(?:unique lines|baris unik)(?: (?:in|of|from|on|di|dari|pada))? (?P<t2>{CLIP}|{MARKED})|(?:dedupe|deduplicate|unique|uniq) (?P<t3>{CLIP}|{MARKED})")
    if m:
        return of("unique", next(filter(None, m.groups())))
    rx = r"(?:regex|regexp|regular expression|ekspresi reguler)"
    m = exact(rf"(?:(?:test|try|check|uji|coba|cek|tes) )?(?:(?:the|this|my|if the|apakah) )?{rx} (?P<p>.+?) (?:against|on|with|in|to|matches|pada|terhadap|di|ke|dengan|cocok dengan) (?P<t>{CLIP}|{MARKED}|[\"'“].+|\S+)|(?:does|apakah) (?:the |this |my )?{rx} (?P<p2>.+?) (?:match|matches|cocok dengan|cocok di|cocok untuk|cocok) (?P<t2>.+)")
    if m:
        pattern = (m["p"] or m["p2"]).strip()
        pattern = pattern[1:-1] if len(pattern) > 2 and pattern[0] + pattern[-1] in ("//", "``", '""', "''", "“”") else pattern
        source, text = _text(m["t"] or m["t2"])
        return does("regex", source, text, pattern)

    # Made up
    if _asked(n, rf"{GET}(?:new |random |baru |v4 )*(?:uuid|guid)(?: ?v?4)?(?: (?:baru|acak|random))*"):
        return does("uuid")
    m = _asked(n, rf"{GET}(?:(?:new|strong|random|secure|safe|good|long|baru|kuat|aman|acak|(?P<a>\d+)[ -](?:character|char|letter|digit)) )*(?:password|kata sandi|sandi|passwordnya)(?: (?:acak|baru|kuat|aman|random|yang|panjang))*(?: (?:of|with|sepanjang|dengan|panjangnya|panjang|that is|has))*(?: (?P<b>\d+)(?: (?:characters|chars|letters|karakter|huruf|digit|long|characters long))?)?(?: (?:for|untuk|buat) [\w .]{{2,30}})?")
    if m and re.search(r"^(?:generate|create|make|give|get|bikin\w*|buat\w*|i need|beri|kasih|new|random|strong|secure)|acak|random|baru", n):
        return does("password", more=m["a"] or m["b"] or "")
    if _asked(n, rf"{GET}(?:new |random |secure |strong |baru |hex |(?:32|64) byte )*(?:secret key|secret token|api key|token|(?<=random )secret|kunci rahasia|kunci api|token rahasia)(?: (?:baru|acak|random|hex))*(?: (?:for|untuk|buat) [\w .]{{2,30}})?") and re.search(r"^(?:generate|create|make|bikin\w*|buat\w*)\b|random|acak", n):
        return does("secret")

    # Time
    unix = r"(?:(?:unix|epoch|posix)(?: ?time)?(?: ?stamp)?|time ?stamp(?: unix)?|waktu unix)"
    if _asked(n, r"(?:(?:what(?:'s| is) |show |give me |berapa )?(?:the )?current (?:unix |epoch )?(?:time ?stamp|unix time|epoch(?: time)?)|(?:what(?:'s| is) the |berapa |show the |give me the )?(?:unix|epoch|posix) ?time(?: ?stamp)?(?: (?:berapa|now|sekarang|saat ini))*|(?:berapa )?time ?stamp (?:unix )?(?:now|sekarang|saat ini)|(?:unix |epoch )time ?stamp|waktu unix(?: berapa)?|berapa (?:unix )?time ?stamp)") or re.fullmatch(r"(?:(?:unix|epoch) )?timestamp (?:now|sekarang|right now)|(?:what(?:'s| is) )?(?:the )?(?:unix|epoch) (?:time|timestamp) (?:right )?now", raw.lower().rstrip("?. ")):
        return None if re.fullmatch(r"(?:what is|what's|apa itu) (?:unix|epoch) ?time(?: ?stamp)?", raw.lower().rstrip("?. ")) else does("unix now")
    m = _asked(n, rf"(?:(?P<h>what|which|when|convert|ubah|tanggal berapa|jam berapa|kapan|konversi)(?: (?:date|time|day|and|is|was|does|itu))* )?(?:the )?(?:(?P<u>{unix}) )?(?P<n>\d{{9,10}}|\d{{13}})(?: (?P<i>(?:{INTO} (?:a |an )?)?(?:date|time|readable date|human time|tanggal|waktu|jam)|itu (?:tanggal berapa|jam berapa|kapan)|tanggal berapa|jam berapa|kapan)(?: (?:and|dan) (?:time|jam|waktu))?)?")
    if m and (m["u"] or m["i"] or m["h"] in ("when", "kapan", "tanggal berapa", "jam berapa") or re.match(r"(?:what|which) (?:date|time|day)", n)):
        return does("unix date", text=m["n"])
    m = _asked(n, rf"(?:what(?:'s| is) |berapa |convert |apa )?(?:the )?{unix} (?:of|for|at|dari|untuk|pada) (?P<d>.+)|(?:convert|ubah|konversi) (?P<d2>\d{{4}}-\d\d-\d\d.*?) {INTO} (?:a |an )?{unix}")
    if m:
        when = _moment(m["d"] or m["d2"], now)
        return does("unix of", text=when.isoformat(timespec="seconds")) if when else None
    if _asked(n, r"(?:(?:what|which) )?(?:is (?:it |this )?)?(?:the )?(?:current )?(?:iso )?week(?: number)?(?: is (?:it|this))?(?: of the year)?|(?:ini |sekarang )?minggu (?:ke|keberapa|ke-? ?berapa)(?: ?berapa)?(?: (?:ini|tahun ini|sekarang))*") and re.search(r"number|what week|which week|ke", n):
        return does("week", text=now.date().isoformat())

    # Numbers
    number = r"-?(?:0x[0-9a-f]+|0b[01]+|0o[0-7]+|\d[\d_]*|\d{1,3}(?:,\d{3})+)"
    fill = rf"(?:{ASK} |convert |ubah |konversi |{TURN} )?(?:the )?(?:number |angka |bilangan )?"
    m = _asked(n, rf"{fill}(?P<n>{number})(?: itu)?(?: (?:berapa|adalah))? {INTO} (?:a |an )?(?P<to>{BASE})(?: (?:number|berapa|itu berapa))?", rf"{fill}(?:(?P<s>{BASE})(?: number)? (?P<n>[0-9a-f]+|{number})|(?P<n2>[0-9a-f]+) (?:(?:in|dalam) )?(?P<s2>{BASE})) {INTO} (?P<to>{BASE})(?: berapa)?", rf"{fill}(?P<to>{BASE})(?:nya)? (?:of|for|dari|untuk) (?P<n>{number})(?: berapa)?", rf"{fill}(?P<n>-?(?:0x[0-9a-f]+|0b[01]+|0o[0-7]+))(?: (?:berapa|itu berapa))?")
    if m:
        g = m.groupdict()
        source = BASES.get(g.get("s") or g.get("s2") or "", 0)
        value = (g.get("n") or g.get("n2")).replace(",", "").replace("_", "")
        try:
            value = int(value, source or (0 if re.match(r"-?0[xbo]", value) else 10))
        except ValueError:
            return None
        return does("base", text=str(value), more=str(BASES[g["to"]] if g.get("to") else 10)) if abs(value) < 2 ** 256 else None
    amount = r"(?P<n>\d[\d,]*(?:\.\d+)?)"
    m = _asked(n, rf"(?:{ASK} |convert |ubah |konversi |how (?:big|much) is |how many )?{amount} ?(?P<a>{SIZES})(?: itu)?(?: (?:berapa|is|are|equals))?(?: {INTO})? (?P<b>{SIZES})(?: berapa)?", rf"(?:berapa|how many) (?P<b>{SIZES}) (?:is|are|in|dalam|itu|untuk|dari) {amount} ?(?P<a>{SIZES})", rf"(?:how (?:big|much) is |seberapa besar |berapa besar )(?P<n>\d[\d,]*) ?(?P<a>bytes?|b)(?P<b>)")
    if m and not (m["b"] and facts.measures(m["a"], m["b"])):
        return does("size", text=m["n"].replace(",", ""), more=f"{m['a']} {m['b'] or ''}".strip())
    m = _asked(n, rf"(?:{ASK} |convert |ubah |konversi |warna |colou?r |the |code )*(?P<c>{COLOUR}|[0-9a-f]{{6}}|[0-9a-f]{{3}}(?= (?:hex )?(?:to|in|ke) (?:rgb|hsl)))(?: hex)? {INTO} (?P<to>rgb|hex|hsl|hexadecimal)(?: berapa)?", rf"(?:{ASK} |the )*(?P<to>rgb|hex|hsl)(?: (?:value|code|kode|nilai))?(?:nya)? (?:of|for|dari|untuk) (?:the )?(?:colou?r |warna )?(?P<c>{COLOUR}|[0-9a-f]{{6}})", rf"(?:what colou?r is|warna apa(?: itu)?|(?:what(?:'s| is) )?(?:the )?colou?r|warna) (?P<c>{COLOUR})(?: (?:itu )?(?:warna )?apa)?(?P<to>)", rf"(?P<c>{COLOUR})(?: itu)? warna apa(?P<to>)")
    if m and not (m["to"] and not re.search(r"[#(]|rgb.*\d.*(?:hex|hsl)|hsl.*\d", m["c"] + " " + m["to"]) and not re.fullmatch(r"(?=.*\d)[0-9a-f]{3}(?:[0-9a-f]{3})?|(?:([a-f])\1){3}", m["c"])):
        return does("colour", text=m["c"], more={"hexadecimal": "hex"}.get(m["to"], m["to"]))

    # Codes and short lines that everybody looks up
    m = _asked(n, rf"(?:{ASK} )?(?:the )?(?:(?:file )?(?:permissions?|mode|izin|hak akses)|chmod)(?: (?:file|mode|permission))? (?P<m>[0-7]{{3,4}}){MEANS}(?: {INTO} (?:letters|words|symbols|huruf|kata-kata))?", rf"(?:{ASK} |convert |ubah )?(?P<m>[0-7]{{3,4}}) {INTO} (?:chmod )?(?:permissions?|huruf izin|izin|rwx)", rf"(?:{ASK} )?(?:the )?(?:(?:file )?(?:permissions?|mode|izin|hak akses)|chmod)? ?(?P<l>[-dl]?(?:[r-][w-][xsst-]){{3}})(?: {INTO} (?:numbers?|octal|digits|angka|oktal))?{MEANS}(?: as a number)?")
    if m:
        letters = m.groupdict().get("l")
        written = re.search(r"(?i)[-dl]?(?:[r-][w-][xst-]){3}", raw)
        return does("chmod", text=written[0] if letters and written else letters or m["m"])
    m = exact(rf"(?:(?:{ASK}|read|baca|when does|when is|kapan)(?: does| is)? )?(?:the |this )?(?P<w>cron(?:tab|job)?|crontab|jadwal cron)?(?: (?:line|expression|schedule|job|baris|jadwal|ekspresi|entry))? ?[\"'`“]?(?P<c>{CRON})[\"'`”]?(?: (?:run|runs|jalan|itu|di cron|in cron|dalam cron|in crontab))*{MEANS}(?: kapan)?")
    if m and (m["w"] or "*" in m["c"] or "@" in m["c"] or re.search(r"\bcron", n)):
        return does("cron", text=re.sub(r" +", " ", m["c"].lower()))
    m = _asked(n, rf"(?:{ASK} )?(?:the |an? )?(?P<w>http(?: (?:status|response|error|code|kode|status code|response code|kode status))*|status(?: code| kode| http)+|kode status(?: http)?|kode http|response code|error|error code|kode error|kode) ?(?P<n>[1-5]\d\d)(?: (?:error|status|code|http))*{MEANS}", rf"(?:{ASK} )?(?:the |an? )?(?P<n>[1-5]\d\d) (?P<w>error|status code|http(?: status| code| error)*|response|status http){MEANS}")
    if m and int(m["n"]) in list(http.HTTPStatus) and (int(m["n"]) >= 400 or not re.fullmatch(r"error|error code|kode error|kode|response", m["w"])):
        return does("http", text=m["n"])
    m = _asked(n, rf"(?:{ASK} )?(?:the |an? )?(?:exit|return|keluar)(?: (?:code|status|kode))+ (?P<n>\d{{1,3}}){MEANS}", rf"(?:{ASK} )?(?:kode (?:keluar|exit)|status keluar) (?P<n>\d{{1,3}}){MEANS}", rf"(?:{ASK} )?(?:the )?(?:exited|finished) with (?:code|status) (?P<n>\d{{1,3}}){MEANS}")
    if m and int(m["n"]) < 256:
        return does("exit", text=m["n"])
    m = re.fullmatch(rf"(?i:{ASK} )?(?i:the )?(?i:error |errno |kode )?(?P<e>E[A-Z0-9]{{3,}})(?i:{MEANS})", line)
    if m and m["e"] in errno.errorcode.values():
        return does("errno", text=m["e"])
    m = _asked(n, rf"(?:{ASK} )?(?:the )?(?:signal|sinyal|kill) -?(?P<n>\d{{1,2}}){MEANS}", rf"(?:{ASK} )?(?:the )?(?:signal |sinyal )?(?P<s>sig[a-z]+\d?)(?: (?:signal|number|nomor berapa))?{MEANS}")
    if m:
        name = (m.groupdict().get("s") or "").upper()
        found = next((s for s in signal.Signals if s.name == name or name == "" and s.value == int(m.groupdict().get("n") or 0)), None)
        return does("signal", text=str(found.value)) if found else None
    m = _asked(n, rf"(?:what|which)(?: is the)?(?: default)? port (?:does|is|do|for|of)(?: the)? ?(?P<s>{PORT})(?: (?:use|run on|listen on|using|on|by default|server))*", rf"(?:what(?:'s| is) )?(?:the )?(?:default|standard|usual|standar) ?port (?:of |for |number of )?(?P<s>{PORT})", rf"(?:what(?:'s| is) )?(?:the )?(?P<s>{PORT})(?: default)? port(?: number)?", rf"(?:berapa )?port (?:default |bawaan |standar )?(?:dari |untuk |buat )?(?P<s>{PORT})(?: (?:berapa|itu berapa))?", rf"(?P<s>{PORT}) (?:pakai|pake|jalan di|di|memakai|menggunakan) port (?:berapa|apa)")
    if m:
        return does("port of", text=m["s"])
    m = _asked(n, r"(?:what(?:'s| is)|what uses) (?:the )?port (?P<p>\d+)(?: (?:usually |normally )?(?:used )?for)?|what (?:normally|usually) (?:uses|runs on) port (?P<p2>\d+)", r"port (?P<p>\d+) (?:itu |biasanya )*(?:untuk|buat) apa|apa (?:itu )?port (?P<p2>\d+)")
    if m and int(m["p"] or m["p2"]) in PORTS.values():
        return does("port for", text=m["p"] or m["p2"])
    named = "|".join(CHARACTERS)
    m = exact(rf"(?:{ASK} )?(?:the )?(?:ascii|unicode)(?:[ -](?:code|value|number|kode|nilai|code ?point|name|nomor))*(?: (?:of|for|dari|untuk))?(?: (?:the )?(?:letter|character|symbol|sign|huruf|karakter|simbol|tanda))? [\"'“`]?(?P<c>\S{{1,2}}|{named})[\"'”`]?(?: (?:berapa|itu berapa))?|(?:kode|nomor|nilai) (?:ascii|unicode)(?:nya)?(?: (?:dari|untuk))?(?: (?:huruf|karakter|simbol))? [\"'“`]?(?P<c2>\S{{1,2}}|{named})[\"'”`]?(?: berapa)?|(?:what|which) character is (?P<c3>[^\x00-\x7f])|karakter apa (?P<c4>[^\x00-\x7f])(?: ini| itu)?")
    c = m and next(filter(None, m.groups()))
    if c and not re.fullmatch(r"(?i)u\+.*|\d\d|is|it|in|an|as|a b", c) and (len(CHARACTERS.get(c.lower(), c)) == 1 or len(unicodedata.normalize("NFC", c)) == 1):
        return does("character", text=f"{ord(CHARACTERS.get(c.lower()) or unicodedata.normalize('NFC', c)):x}")
    m = _asked(n, rf"(?:{ASK} |which )?(?:the )?(?:character |letter |karakter |huruf )?(?:is |with |dengan )?(?:the )?(?:ascii |unicode |code |kode |code point |number )*(?:u\+|\\u|0x)(?P<h>[0-9a-f]{{4,6}})(?: (?:itu |ini )?(?:karakter |huruf )?apa)?", r"(?:(?:what|which) (?:character|letter) (?:is|has)(?: the)? |karakter |huruf )?(?:ascii|unicode|kode ascii|ascii code)(?: code| kode| number)? (?P<d>\d{2,6})(?: (?:itu )?(?:karakter |huruf )?apa)?")
    if m:
        code = int(m.groupdict().get("h") or "0", 16) or int(m.groupdict().get("d") or 0)
        return does("character", text=f"{code:x}") if 0 < code < 0x110000 and not 0xD800 <= code < 0xE000 else None
    newer = r"(?:newer|older|higher|lower|greater|later|bigger|smaller|baru|lama|tinggi|rendah|besar|kecil)"
    m = _asked(n, rf"(?:is|apakah) (?:version |versi )?(?P<a>{VERSION}) (?:lebih )?{newer} (?:than|dari|daripada) (?:version |versi )?(?P<b>{VERSION})", rf"(?:what|which)(?: version)?(?: is| one is)?(?: the)? {newer}(?: version)?,? (?P<a>{VERSION}) (?:or|atau) (?P<b>{VERSION})", rf"(?:compare|bandingkan)(?: (?:the )?versions?| versi)? (?P<a>{VERSION}) (?:and|with|to|dan|dengan|vs) (?P<b>{VERSION})", rf"(?:mana )?(?:versi )?(?:yang |mana yang )?lebih {newer},? (?:versi )?(?P<a>{VERSION}) (?:atau|or|sama|dan) (?:versi )?(?P<b>{VERSION})",
               rf"(?:versi )?(?P<a>{VERSION}) (?:atau|dan|sama|or|and) (?:versi )?(?P<b>{VERSION}),? (?:mana )?(?:yang |which is |mana yang )?(?:lebih )?{newer}(?: (?:yang )?mana)?")
    if m and (re.search(r"version|versi|newer|older|later|\bbaru|\blama", n) or max(m["a"].count("."), m["b"].count(".")) > 1):
        return does("versions", text=m["a"], more=m["b"])

    how = re.fullmatch(r"(?:how (?:do|can|would|should) (?:i|you|we)|how to|(?:gimana|bagaimana)(?: cara(?:nya)?)?(?: (?:saya|aku|untuk|buat))?|cara(?:nya)?(?: (?:untuk|buat))?|(?:what(?:'s| is) the )?(?:git |linux |shell )?command (?:to|for)|(?:apa )?(?:perintah|command)(?:nya)? (?:untuk|buat|git untuk)) (.+)", n)
    if how:
        wish = re.sub(r" (?:in|on|with|using|di|dengan|pakai|pake) (?:the )?(?:git|linux|arch|arch linux|(?:the )?terminal|shell|command line|bash)$", "", how[1])
        found = next((i for i, (pattern, *_) in enumerate(HOW) if re.fullmatch(pattern, wish)), None)
        if found is not None:
            return does("how", text=str(found))
    return None


def _moment(words, now):
    """A date, with or without a time, in the time of this computer."""
    from . import times
    m = re.fullmatch(r"(\d{4}-\d\d-\d\d)(?:[t ](\d\d?:\d\d(?::\d\d)?))?(?: ?(z|utc))?", words.strip())
    if m:
        try:
            when = datetime.fromisoformat(f"{m[1]}T{(m[2] or '00:00').zfill(5 if (m[2] or '').count(':') < 2 else 8)}")
        except ValueError:
            return None
        return when.replace(tzinfo=timezone.utc) if m[3] else when
    day = facts.date_in(words, now.date()) or times.day(words, now)
    if day:
        return datetime(day.year, day.month, day.day)
    when, rest = times.find(words, now)
    return when if when and not rest else None


# What is asked again and again, and has one right answer: (how it is asked for, the command, in English, in Indonesian).
A = r"(?:an? |the |my |this |that |some |semua |all )*"
HOW = [
    (rf"(?:undo|revert|batalkan|membatalkan|balikin|batalin) {A}(?:last |latest |previous )?commit(?: (?:terakhir|yang terakhir|barusan))?(?: (?:without losing (?:my )?changes|but keep (?:the |my )?changes|tanpa kehilangan perubahan))?", "git reset --soft HEAD~1", "takes back the last commit and keeps your changes. If it is pushed already, use git revert HEAD instead", "membatalkan commit terakhir dan perubahannya tetap ada. Kalau sudah di-push, pakai git revert HEAD"),
    (rf"(?:unstage|un-?add|undo git add|undo {A}git add|membatalkan git add|batalkan git add|unstage) ?{A}(?:files?|file|berkas|changes)?", "git restore --staged FILE", "takes a file out of the next commit, and keeps your changes", "mengeluarkan berkas dari commit berikutnya, perubahannya tetap ada"),
    (rf"(?:discard|throw away|undo|revert|drop|membuang|buang|batalkan|membatalkan) {A}(?:local )?(?:changes?|perubahan)(?: (?:in|to|di|pada) {A}(?:file|berkas))?", "git restore FILE", "throws the changes in a file away. They cannot be brought back", "membuang perubahan di sebuah berkas. Perubahan itu tidak bisa dikembalikan"),
    (rf"(?:change|edit|amend|fix|ubah|mengubah|ganti|mengganti|memperbaiki) {A}(?:last |latest |previous )?(?:commit message|pesan commit|commit)(?: (?:terakhir|yang terakhir|message))*", "git commit --amend", "opens the message of the last commit to change it. Only do that before it is pushed", "membuka pesan commit terakhir untuk diubah. Lakukan hanya sebelum di-push"),
    (rf"(?:create|make|start|buat|membuat|bikin) {A}(?:new )?(?:git )?branch(?: baru)?", "git switch --create NAME", "makes a new branch and goes there", "membuat branch baru dan pindah ke sana"),
    (rf"(?:switch|change|go|pindah|ganti|berpindah)(?: (?:to|ke|between))? {A}(?:other |another |different )?(?:git )?branch(?:es)?(?: lain)?", "git switch NAME", "goes to another branch", "pindah ke branch lain"),
    (rf"(?:delete|remove|hapus|menghapus) {A}(?:local )?(?:git )?branch(?: lokal)?", "git branch --delete NAME", "deletes a branch that has been merged", "menghapus branch yang sudah digabung"),
    (rf"(?:rename|ganti nama|mengganti nama|ubah nama) {A}(?:git )?branch", "git branch --move NEW-NAME", "gives the branch you are on a new name", "mengganti nama branch yang sedang dipakai"),
    (rf"(?:merge|gabungkan|menggabungkan|gabung) {A}(?:git |two |dua )?branch(?:es)?(?: into (?:main|another))?", "git merge NAME", "brings another branch into the one you are on", "menggabungkan branch lain ke branch yang sedang dipakai"),
    (rf"(?:stash|put away|simpan sementara|menyimpan sementara) {A}(?:changes|perubahan|work)", "git stash", "puts your changes aside, and git stash pop brings them back", "menyisihkan perubahan, dan git stash pop mengembalikannya"),
    (rf"(?:see|find out|know|tell|lihat|melihat|tahu) who (?:wrote|changed) {A}line(?: of code)?|(?:lihat|melihat|tahu) siapa yang (?:menulis|mengubah|ubah) (?:sebuah )?baris(?: kode)?", "git blame FILE", "shows who changed each line last", "menunjukkan siapa yang terakhir mengubah tiap baris"),
    (rf"(?:stop tracking|untrack|remove from git but keep|berhenti melacak) {A}(?:file|berkas)(?: in git)?", "git rm --cached FILE", "makes git forget a file that stays on the disk. Add its name to .gitignore too", "membuat git melupakan berkas, tapi berkasnya tetap ada. Tambahkan juga namanya ke .gitignore"),
    (rf"(?:make|jadikan|buat|membuat) {A}(?:script|file|skrip|berkas)(?: (?:executable|bisa dijalankan|bisa dieksekusi))", "chmod +x FILE", "allows a file to be run as a program", "membuat berkas bisa dijalankan sebagai program"),
    (rf"(?:find|see|check|cari|mencari|lihat|cek|mengecek) (?:out )?(?:what|which (?:process|program)|apa|proses|program|proses apa)(?: (?:is|yang|uses|using|runs|running|pakai|memakai|apa|on|di))* {A}port(?: \d+)?", "ss -ltnp 'sport = :3000'", "shows what listens on port 3000. Or ask me", "menunjukkan apa yang memakai port 3000. Atau tanya saya"),
    (rf"(?:kill|stop|matikan|mematikan|hentikan|menghentikan) {A}process|(?:matikan|mematikan|hentikan|menghentikan|kill) (?:sebuah )?proses", "kill PID", "asks a process to end, and kill -9 PID ends it at once", "meminta proses berhenti, dan kill -9 PID menghentikannya seketika"),
    (rf"(?:find|search for|cari|mencari) {A}(?:file|files|berkas) by (?:its )?name|(?:cari|mencari) (?:file|berkas) (?:berdasarkan|menurut|dari) nama(?:nya)?", "find . -iname '*NAME*'", "finds files by their name, in this folder and below", "mencari berkas menurut namanya, di folder ini dan di bawahnya"),
    (rf"(?:search|find|grep|cari|mencari) (?:for )?{A}(?:text|string|word|teks|kata|tulisan) (?:in|inside|di|dalam|di dalam) {A}(?:files|file|folder|berkas|isi file)", "rg TEXT", "finds a text in all files of this folder", "mencari teks di semua berkas folder ini"),
    (rf"(?:extract|unpack|untar|open|ekstrak|mengekstrak|buka|membuka) {A}(?:tar|tarball|tar\.gz|tgz|tar\.xz|tar file|file tar|file tar\.gz|tar\.gz file)", "tar -xf FILE", "unpacks an archive into this folder", "membuka arsip ke folder ini"),
    (rf"(?:create|make|buat|membuat|bikin) {A}(?:tar|tarball|tar\.gz|tgz|file tar|file tar\.gz|tar\.gz file|arsip tar)", "tar -czf NAME.tar.gz FOLDER", "packs a folder into an archive", "mengemas folder menjadi arsip"),
    (rf"(?:create|make|set up|buat|membuat|bikin) {A}(?:python )?(?:virtual environment|virtualenv|venv|virtual env)(?: python)?(?: in python)?", "python -m venv .venv", "makes the environment, and source .venv/bin/activate turns it on", "membuat lingkungannya, dan source .venv/bin/activate mengaktifkannya"),
    (rf"(?:create|make|buat|membuat|bikin) {A}(?:symlink|symbolic link|soft link|tautan simbolik)", "ln -s TARGET NAME", "makes NAME point to TARGET", "membuat NAME menunjuk ke TARGET"),
    (rf"(?:follow|watch|tail|ikuti|mengikuti|pantau|memantau) {A}(?:service |layanan )?(?:logs?|log file|journal)(?: (?:of|dari) {A}(?:service|layanan))?", "journalctl --follow --unit NAME", "shows the log of a service as it grows, and tail -f FILE does so for a file", "menampilkan log layanan secara langsung, dan tail -f FILE untuk sebuah berkas"),
    (rf"(?:restart|mulai ulang|memulai ulang) {A}(?:systemd )?(?:service|layanan)", "sudo systemctl restart NAME", "starts a service again", "memulai ulang layanan"),
    (r"(?:exit|quit|leave|close|get out of|keluar dari|keluar|menutup|tutup) (?:neo)?vim?", "Escape, then :q!", "leaves without saving, and :wq saves first", "keluar tanpa menyimpan, dan :wq menyimpan dulu"),
    (rf"(?:generate|create|make|buat|membuat|bikin) {A}(?:new )?(?:ssh[- ]?keys?|kunci ssh|ssh key pair)(?: baru)?", "ssh-keygen -t ed25519", "makes a new pair of keys. The file that ends in .pub is the one to give away", "membuat sepasang kunci baru. Berkas yang berakhiran .pub yang boleh dibagikan"),
    (rf"(?:set|define|export|atur|mengatur|membuat|set up) {A}(?:environment variable|env var|env variable|variabel lingkungan|environment variables)", "export NAME=value", "sets a variable for this shell and what it starts", "mengatur variabel untuk shell ini dan yang dijalankannya"),
    (rf"(?:copy|send|salin|menyalin|kirim|mengirim) {A}(?:file|files|berkas) (?:over|with|via|lewat|through|dengan) (?:ssh|scp)", "scp FILE USER@HOST:FOLDER", "copies a file to another computer", "menyalin berkas ke komputer lain"),
]


# ---- Saying it

def plain(text, most=100):
    """Words from outside on one line, without signs that cannot be seen."""
    text = re.sub(r"\s+", " ", "".join(c for c in text if c.isprintable() or c in " \n\t")).strip()
    return text if len(text) <= most else text[:most - 1].rstrip() + "…"


def listed(items, most=4):
    """("a, b and 3 more", "a, b, dan 3 lagi")"""
    items, left = list(items[:most]), len(items) - most
    if left > 0:
        return ", ".join(items) + f" and {left} more", ", ".join(items) + f", dan {left} lagi"
    if len(items) < 2:
        return ("".join(items),) * 2
    return ", ".join(items[:-1]) + " and " + items[-1], ", ".join(items[:-1]) + (", dan " if len(items) > 2 else " dan ") + items[-1]


def many(count, word, words=""):
    return f"{count:,} {word if count == 1 else words or word + 's'}"


def dots(count):
    """1234 as it is written in Indonesian."""
    return f"{count:,}".replace(",", ".")


def span(seconds):
    """A length of time in one unit, in both languages."""
    for size, name, nama in ((365 * 86400, "year", "tahun"), (30 * 86400, "month", "bulan"), (7 * 86400, "week", "minggu"), (86400, "day", "hari"), (3600, "hour", "jam"), (60, "minute", "menit")):
        if seconds >= size:
            return many(int(seconds // size), name), f"{int(seconds // size)} {nama}"
    return many(max(0, int(seconds)), "second"), f"{max(0, int(seconds))} detik"


def ago(moment):
    en, id_ = span(time.time() - int(moment))
    return en + " ago", id_ + " yang lalu"


def size(count):
    """Bytes as people read them: 1.5 GB."""
    for unit, name in ((1e12, "TB"), (1e9, "GB"), (1e6, "MB"), (1e3, "kB")):
        if count >= unit:
            return f"{count / unit:.1f} {name}".replace(".0 ", " ")
    return f"{int(count)} bytes"


def comma(text):
    return text.replace(".", ",")


def short(path):
    """A path as it is said: ~/code/app."""
    home = os.path.expanduser("~")
    return "~" + path[len(home):] if path == home or path.startswith(home + os.sep) else path


# ---- Which project

SHELLS = {"bash", "zsh", "fish", "sh", "dash", "nu", "ksh", "tcsh", "elvish", "xonsh"}
SKIPPED = {"node_modules", "__pycache__", "target", "dist", "build", "vendor", "venv"}
KINDS = [("Cargo.toml", "Rust"), ("package.json", "JavaScript"), ("pyproject.toml", "Python"), ("setup.py", "Python"), ("requirements.txt", "Python"), ("go.mod", "Go"), ("pom.xml", "Java (Maven)"), ("build.gradle", "Java (Gradle)"), ("build.gradle.kts", "Kotlin (Gradle)"),
         ("composer.json", "PHP"), ("Gemfile", "Ruby"), ("pubspec.yaml", "Dart"), ("CMakeLists.txt", "C or C++ (CMake)"), ("meson.build", "Meson"), ("PKGBUILD", "Arch package"), ("justfile", "just"), ("Makefile", "Make")]
LANGUAGES = {"py": "Python", "rs": "Rust", "js": "JavaScript", "mjs": "JavaScript", "cjs": "JavaScript", "jsx": "JavaScript", "ts": "TypeScript", "tsx": "TypeScript", "go": "Go", "c": "C", "h": "C", "cpp": "C++", "cc": "C++", "cxx": "C++", "hpp": "C++", "java": "Java", "kt": "Kotlin", "kts": "Kotlin",
             "rb": "Ruby", "php": "PHP", "sh": "Shell", "bash": "Shell", "zsh": "Shell", "fish": "Shell", "lua": "Lua", "qml": "QML", "html": "HTML", "css": "CSS", "scss": "CSS", "vue": "Vue", "svelte": "Svelte", "swift": "Swift", "dart": "Dart", "cs": "C#", "sql": "SQL", "zig": "Zig", "hs": "Haskell",
             "ex": "Elixir", "exs": "Elixir", "ml": "OCaml", "scala": "Scala", "r": "R", "jl": "Julia", "pl": "Perl", "nix": "Nix", "md": "Markdown", "toml": "TOML", "yaml": "YAML", "yml": "YAML"}


def _processes():
    """{process: (its parent, its terminal, its name)}"""
    found = {}
    for p in os.listdir("/proc"):
        if p.isdigit():
            try:
                with open(f"/proc/{p}/stat", encoding="utf-8", errors="replace") as f:
                    text = f.read()
            except OSError:
                continue
            name, rest = text[text.index("(") + 1:text.rindex(")")], text[text.rindex(")") + 2:].split()
            found[int(p)] = (int(rest[1]), int(rest[4]), name)
    return found


def _folder_of(window):
    """The folder in which the shell of this window works. With several tabs, that of the terminal that was used last."""
    all_, below, todo = _processes(), {}, [(window, 0)]
    while todo:
        process, depth = todo.pop()
        below[process] = depth
        todo += [(p, depth + 1) for p, (parent, _, _) in all_.items() if parent == process and p not in below]

    def used(terminal):
        try:                                         # the number of the terminal as /proc writes it: major and minor in one
            s = os.stat(f"/dev/pts/{(terminal & 0xff) | (terminal >> 12 & 0xfff00)}")
            return max(s.st_atime, s.st_mtime)
        except OSError:
            return 0
    shells = sorted((p for p in below if p in all_ and all_[p][2] in SHELLS), key=lambda p: (used(all_[p][1]), below[p]), reverse=True)
    for process in [*shells, window]:
        try:
            return os.readlink(f"/proc/{process}/cwd")
        except OSError:
            continue
    return ""


def root(folder):
    """The project that this folder belongs to, or ""."""
    home, folder = os.path.realpath(os.path.expanduser("~")), os.path.realpath(folder)
    while folder not in (home, "/"):
        if os.path.exists(os.path.join(folder, ".git")) or any(os.path.exists(os.path.join(folder, mark)) for mark, _ in KINDS):
            return folder
        folder = os.path.dirname(folder)
    return ""


def repository(folder):
    """The folder of the git repository around this one, or "". One repository may hold several projects."""
    folder = os.path.realpath(folder)
    while folder != "/":
        if os.path.exists(os.path.join(folder, ".git")):
            return folder
        folder = os.path.dirname(folder)
    return ""


def find_project(name, seconds=2):
    """A folder by its name, or its path. A project comes before a folder that is none, and the one that is less deep first."""
    if "/" in name or name.startswith("~"):
        path = os.path.realpath(os.path.expanduser(name))
        return path if os.path.isdir(path) else ""
    bare = lambda text: re.sub(r"[-_. ]", "", text.lower())
    want, home, until, found = bare(name), os.path.expanduser("~"), time.monotonic() + seconds, []
    for folder, inside, _ in os.walk(home):
        depth = os.path.relpath(folder, home).count(os.sep) + (folder != home)
        inside[:] = [] if depth > 3 else [d for d in inside if not d.startswith(".") and d not in SKIPPED]
        found += [(root(os.path.join(folder, d)) != os.path.realpath(os.path.join(folder, d)), depth, os.path.join(folder, d)) for d in inside if bare(d) == want]
        if time.monotonic() > until:
            break
    return os.path.realpath(min(found)[2]) if found else ""


def _read(folder, name):
    try:
        with open(os.path.join(folder, name), "rb") as f:
            return f.read(2_000_000).decode("utf-8", "replace")
    except OSError:
        return ""


def _table(folder, name):
    """A TOML or JSON file, {} if it is not there or broken."""
    try:
        found = (tomllib.loads if name.endswith(".toml") else json.loads)(_read(folder, name))
        return found if isinstance(found, dict) else {}
    except ValueError:
        return {}


def _inner(table, *keys):
    for key in keys:
        table = table.get(key) if isinstance(table, dict) else None
    return table


# ---- The commands of a project

def _targets(folder):
    return re.findall(r"^([A-Za-z][\w-]*)\s*:(?!=)", _read(folder, "Makefile"), re.M)


def _scripts(folder):
    return {k: v for k, v in (_inner(_table(folder, "package.json"), "scripts") or {}).items() if isinstance(v, str) and re.fullmatch(r"[\w:.-]+", k) and not k.startswith("-")}


def command_for(folder, wish):
    """The command for the tests, the build, the linter or the formatter, as this folder wants it, or None."""
    has = lambda *names: any(os.path.exists(os.path.join(folder, n)) for n in names)
    if has("Cargo.toml"):
        return {"tests": ["cargo", "test"], "build": ["cargo", "build"], "lint": ["cargo", "clippy"], "format": ["cargo", "fmt"]}[wish]
    if has("package.json"):
        scripts, manager = _scripts(folder), "pnpm" if has("pnpm-lock.yaml") else "yarn" if has("yarn.lock") else "bun" if has("bun.lock", "bun.lockb") else "npm"
        name = next((s for s in {"tests": ("test",), "build": ("build", "compile"), "lint": ("lint",), "format": ("format", "fmt", "prettier")}[wish] if s in scripts and "no test specified" not in scripts[s]), None)
        if name:
            return [manager, "run", name]
    if has("go.mod"):
        return {"tests": ["go", "test", "./..."], "build": ["go", "build", "./..."], "lint": ["go", "vet", "./..."], "format": ["go", "fmt", "./..."]}[wish]
    python = next((p for p in (".venv/bin/python", "venv/bin/python") if has(p)), "python3")
    tests = [f for d in ("tests", "test", ".") if os.path.isdir(os.path.join(folder, d)) for f in sorted(os.listdir(os.path.join(folder, d))) if re.fullmatch(r"test_\w+\.py|\w+_test\.py", f)]
    settings = _read(folder, "pyproject.toml") + _read(folder, "setup.cfg") + _read(folder, "tox.ini") + _read(folder, "requirements.txt") + _read(folder, "requirements-dev.txt")
    if has("pyproject.toml", "setup.py", "setup.cfg", "requirements.txt", "pytest.ini") or tests:
        def tool(name, *more):                       # the one of the project's own environment comes first
            return [f".venv/bin/{name}", *more] if has(f".venv/bin/{name}") else [name, *more]
        if wish == "tests" and (has("pytest.ini", "conftest.py", "tests/conftest.py") or "pytest" in settings):
            return tool("pytest", "-q")
        if wish == "tests" and tests:
            where = next(d for d in ("tests", "test", ".") if os.path.isdir(os.path.join(folder, d)) and tests[0] in os.listdir(os.path.join(folder, d)))
            return [python, "-m", "unittest", "discover", "-s", where]
        if wish in ("lint", "format") and has("pyproject.toml", "ruff.toml", "setup.cfg", "requirements.txt"):
            if wish == "format" and "black" in settings and "ruff" not in settings:
                return tool("black", ".")
            return tool("ruff", *(["check", "."] if wish == "lint" else ["format", "."]))
        if wish == "build" and has("pyproject.toml", "setup.py"):
            return [python, "-m", "build"]
    for mark, program, doing in (("gradlew", "./gradlew", {"tests": ["test"], "build": ["build"]}), ("pom.xml", "mvn", {"tests": ["test"], "build": ["package"]}), ("meson.build", "meson", {"tests": ["test", "-C", "build"], "build": ["compile", "-C", "build"]})):
        if has(mark) and wish in doing:
            return [program, *doing[wish]]
    if has("CMakeLists.txt") and wish in ("tests", "build") and has("build/CMakeCache.txt"):
        return ["cmake", "--build", "build"] if wish == "build" else ["ctest", "--test-dir", "build", "--output-on-failure"]
    targets = _targets(folder)
    if targets or has("Makefile"):
        name = next((t for t in {"tests": ("test", "tests", "check"), "build": ("build", "all"), "lint": ("lint",), "format": ("format", "fmt")}[wish] if t in targets), None)
        if name or wish == "build":
            return ["make", name] if name else ["make"]
    if has("justfile"):
        name = next((t for t in {"tests": ("test",), "build": ("build",), "lint": ("lint",), "format": ("format", "fmt")}[wish] if re.search(rf"^{t}\b.*:", _read(folder, "justfile"), re.M)), None)
        if name:
            return ["just", name]
    return ["makepkg"] if wish == "build" and has("PKGBUILD") else None


# Everything that project_run() may start. Nothing here forces, resets, cleans or deletes; what is not here is refused before it is
# even asked for.
BRANCH = r"(?!-)[\w./#@+-]+"
MAY_RUN = [re.compile(p) for p in (
    r"git\0commit(?:\0--all)?\0--message=[^\0]+", rf"git\0push(?:\0--set-upstream\0{BRANCH}\0{BRANCH})?", r"git\0pull\0--ff-only", r"git\0fetch", rf"git\0switch(?:\0--create)?\0{BRANCH}", r"git\0stash",
    r"cargo\0(?:test|build|clippy|fmt)", r"(?:npm|pnpm|yarn|bun)\0run\0(?!-)[\w:.-]+", r"go\0(?:test|build|vet|fmt)\0\./\.\.\.", r"(?:\.venv/bin/)?pytest\0-q", r"(?:\.venv/bin/)?ruff\0(?:check|format)\0\.", r"(?:\.venv/bin/)?black\0\.",
    r"(?:\.?venv/bin/python|python3)\0-m\0(?:build|unittest\0discover\0-s\0(?:tests?|\.))", r"(?:\./gradlew|mvn)\0(?:test|build|package)", r"meson\0(?:test|compile)\0-C\0build", r"cmake\0--build\0build", r"ctest\0--test-dir\0build\0--output-on-failure",
    r"make(?:\0(?:tests?|check|build|all|lint|format|fmt))?", r"just\0(?:test|build|lint|format|fmt)", r"makepkg")]
TITLES = {"commit": "Commit this?", "push": "Push this?", "pull": "Pull from the server?", "fetch": "Fetch from the server?", "switch": "Go to this branch?", "stash": "Put your changes in the stash?"}


def checked(command, folder):
    """The list of arguments, if project_run() may run it there, else ValueError."""
    try:
        arguments = shlex.split(command)
    except ValueError:
        arguments = []
    if not any(p.fullmatch("\0".join(arguments)) for p in MAY_RUN) or not all(c.isprintable() for c in command + folder) or not os.path.isabs(folder):
        raise ValueError("I do not run that command in a project.")
    return arguments


def question(command, folder):
    """(title, detail): the command as it will run, and where."""
    words = shlex.split(command)
    title = TITLES.get(words[1], "Run this command?") if words[0] == "git" else "Run this? It is a program of the project."
    return title, f"{command}\nin {folder}"


FIRST = [re.compile(p, re.M) for p in (
    r"^error(?:\[\w+\])?: (?P<m>.+)\n\s*--> (?P<f>[^:\n]+):(?P<l>\d+)",                     # rustc
    r"panicked at (?P<f>[^:\n]+):(?P<l>\d+):\d+:\n(?P<m>.+)",
    r"^(?P<f>[^\s(:]+)\((?P<l>\d+),\d+\): error (?P<m>.+)",                                  # tsc
    r"^\s*(?P<f>[^\s:]+\.\w+):(?P<l>\d+):(?:\d+:)? (?:fatal )?error:? (?P<m>.+)",            # gcc, clang
    r"^\s*(?P<f>[^\s:]+\.(?!\w*:\d+:\d+\))\w+):(?P<l>\d+):(?:\d+:)? (?!warning|note)(?P<m>.+)",        # go, pytest, ruff
    r"\((?P<f>[^\s():]+\.[jt]sx?):(?P<l>\d+):\d+\)(?P<m>)")]


def first_error(out):
    """(file, line, message) of the first error in what a tool printed, or None."""
    block = re.search(r"^(?:FAIL|ERROR): .+\n-+\n(?P<b>(?:.*\n)+?)(?=\n|=====|-----|\Z)", out + "\n", re.M)      # unittest
    if block:
        places = [p for p in re.findall(r'File "([^"]+)", line (\d+)', block["b"]) if "/unittest/" not in p[0]]
        lines = [line for line in block["b"].splitlines() if line.strip() and not line.startswith(" ")]
        if places:
            return os.path.basename(places[-1][0]), places[-1][1], lines[-1] if lines else ""
    for pattern in FIRST:
        m = pattern.search(out)
        if m:
            return m["f"].removeprefix("./"), m["l"], m["m"].strip()
    m = re.search(r"^(?P<f>/\S+\.\w+)\n\s+(?P<l>\d+):\d+\s+error\s+(?P<m>.+?)(?:\s{2,}|$)", out, re.M)      # eslint
    return (os.path.basename(m["f"]), m["l"], m["m"]) if m else None


def counts(out):
    """(passed, failed) of a test run, or None when it does not say."""
    add = lambda pattern: sum(int(n) for n in re.findall(pattern, out, re.M))
    if re.search(r"^test result: ", out, re.M):                                              # cargo
        return add(r"^test result: .*?(\d+) passed"), add(r"^test result: .*?(\d+) failed")
    m = re.search(r"^Ran (\d+) tests? in ", out, re.M)                                       # unittest
    if m:
        bad = re.search(r"^FAILED \((.+)\)", out, re.M)
        failed = sum(int(n) for n in re.findall(r"(?:failures|errors|unexpected successes)=(\d+)", bad[1])) if bad else 0
        skipped = re.search(r"^(?:OK|FAILED) \(.*?skipped=(\d+)", out, re.M)
        return max(0, int(m[1]) - failed - (int(skipped[1]) if skipped else 0)), failed
    m = re.search(r"^\D*100% tests passed.* out of (\d+)|(\d+) tests failed out of (\d+)", out, re.M)         # ctest
    if m:
        return (int(m[1]), 0) if m[1] else (int(m[3]) - int(m[2]), int(m[2]))
    line = (re.findall(r"^\s*Tests:?\s+.*(?:passed|failed).*$", out, re.M) or re.findall(r"^=* ?(?:\d+ \w+(?:, )?)+ in [\d.:]+.*$", out, re.M) or [""])[-1]       # jest, vitest, pytest
    if re.search(r"\d+ (?:passed|failed|error)", line):
        of = lambda word: sum(int(n) for n in re.findall(rf"(\d+) {word}", line))
        return of("passed"), of("failed") + of("errors?")
    if re.search(r"^(?:#|ℹ) pass \d+", out, re.M):                                           # node --test
        return add(r"^(?:#|ℹ) pass (\d+)"), add(r"^(?:#|ℹ) fail (\d+)")
    if re.search(r"^\s*\d+ passing", out, re.M):                                             # mocha
        return add(r"^\s*(\d+) passing"), add(r"^\s*(\d+) failing")
    return None


def summary(out, code, tests):
    """What came of it, in one or two sentences."""
    found, first = counts(out) if tests else None, first_error(out) if code else None
    where = (f" The first error is in {plain(first[0], 60)}, line {first[1]}" + (f": {plain(first[2], 140).rstrip('.')}." if first[2] else "."), f" Kesalahan pertama di {plain(first[0], 60)}, baris {first[1]}" + (f": {plain(first[2], 140).rstrip('.')}." if first[2] else ".")) if first else ("", "")
    if found and sum(found) and (found[1] or not code):
        passed, failed = found
        if not failed:
            return both(f"All {passed} tests passed." if passed > 1 else "The one test passed.", f"Semua {passed} tes lulus." if passed > 1 else "Satu-satunya tes lulus.")
        return both(f"{failed} of {passed + failed} tests failed.{where[0]}", f"{failed} dari {passed + failed} tes gagal.{where[1]}")
    if not code:
        if tests:
            return both("It ended well, but it does not say how many tests there were.", "Selesai dengan baik, tapi tidak disebutkan berapa jumlah tesnya.")
        return both("It is done, without errors.", "Selesai, tanpa kesalahan.")
    last = next((line for line in reversed(out.splitlines()) if line.strip()), "")
    if not first and last:
        where = f" It says: {plain(last, 160).rstrip('.')}.", f" Katanya: {plain(last, 160).rstrip('.')}."
    return both(f"It failed.{where[0]}", f"Gagal.{where[1]}")


# ---- Doing it

class Dev:
    """What the three tools do. `tools` is the Tools they belong to: it runs the programs and asks the user."""

    def __init__(self, tools):
        self.tools, self.last = tools, ""            # last: the project that was named or used last

    def run(self, *command, **more):
        return self.tools.run(*command, **more)

    async def _in_thread(self, function, *args):
        return await asyncio.get_running_loop().run_in_executor(None, function, *args)

    async def _printed(self, *command, **more):
        """What it printed, or "" when it found nothing. Searching programs say "nothing" with an error."""
        try:
            return await self.run(*command, **{"limit": 2_000_000, **more})
        except OSError as e:
            if getattr(e, "code", None) == 1:
                return getattr(e, "output", "")
            raise

    async def front(self):
        """The folder of the terminal in front, or "" when there is none that belongs to a project."""
        try:
            window = json.loads(await self.run("hyprctl", "activewindow", "-j") or "{}").get("pid", 0)
        except (OSError, ValueError, AttributeError):
            return ""
        folder = await self._in_thread(_folder_of, window) if isinstance(window, int) and window > 1 else ""
        return folder if folder and root(folder) else ""

    async def chosen(self):
        """The folder in front, else the one of the last project, else ""."""
        return await self.front() or (self.last if os.path.isdir(self.last) else "")

    async def where(self, name=""):
        """The folder that is meant: the one that is named, the one in front, or the last one."""
        if name:
            folder = await self._in_thread(find_project, name)
            if not folder:
                raise ValueError(both(f"I found no folder called {plain(name)}.", f"Tidak ada folder bernama {plain(name)}."))
        else:
            folder = await self.chosen()
        if not folder:
            raise ValueError(both("I do not know which project you mean. Click on its terminal first, or say the name of its folder.", "Saya tidak tahu proyek mana yang dimaksud. Klik terminalnya dulu, atau sebutkan nama foldernya."))
        self.last = folder
        return folder

    async def project(self, what, about="", more="", where=""):
        folder = await self.where(where)
        name = plain(os.path.basename((what in GIT and repository(folder)) or root(folder) or folder))
        if what == "use":
            return both(f"Your questions are about {name} now, in {short(folder)}, unless another project is in front.", f"Pertanyaan berikutnya tentang {name}, di {short(folder)}, kecuali ada proyek lain di depan.")
        if what in DO:
            return await self._do(folder, name, what)
        here = getattr(self, "_" + what.replace(" ", "_"))
        return await here(folder, name, *([about, more] if what == "commit" else [about] if what in ("switch", "new branch", "day", "commits", "who", "defined", "used", "search") else []))

    async def _kind(self, folder, name):
        folder = root(folder) or folder
        kinds = list(dict.fromkeys(kind for mark, kind in KINDS if os.path.exists(os.path.join(folder, mark))))
        if kinds == ["JavaScript"] and os.path.exists(os.path.join(folder, "tsconfig.json")):
            kinds = ["TypeScript"]
        if not kinds:
            lines = await self._in_thread(_count, await self._files(folder))
            kinds = [max(lines, key=lambda k: lines[k][0])] if lines else []
        en, id_ = listed(kinds)
        return both(f"This is {name}, in {short(folder)}" + (f": {en}." if kinds else ", and I do not see what kind of project it is."), f"Ini {name}, di {short(folder)}" + (f": {id_}." if kinds else ", tapi jenis proyeknya tidak terlihat."))

    # Git

    async def git(self, folder, *arguments):
        """Reads from git. The switches keep the settings of a strange repository from starting programs, and leave its index alone."""
        try:
            return await self.run("git", "-C", folder, *await self._no_filters(folder), "--no-pager", "--no-optional-locks", "--literal-pathspecs", "-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", "-c", "log.showSignature=false", "-c", "color.ui=false", "-c", "core.quotePath=false",
                                  *arguments, limit=4_000_000)
        except OSError as e:
            if "not a git repository" in str(getattr(e, "output", "")) + str(e):
                raise ValueError(both(f"{plain(os.path.basename(folder))} is not a git repository.", f"{plain(os.path.basename(folder))} bukan repositori git.")) from None
            raise

    async def _no_filters(self, folder):
        """Switches against the filters that the repository itself brings, which git would run to compare a file. The user's own, such as Git LFS, stay."""
        try:
            parts = (await self.run("git", "-C", folder, "config", "-z", "--includes", "--show-scope", "--get-regexp", r"^filter\..*\.(clean|smudge|process)$")).split("\0")
        except OSError:                              # there are none, or this is no repository: that is told by what comes next
            return []
        names = {key.partition("\n")[0].split(".", 1)[1].rpartition(".")[0] for scope, key in zip(parts[::2], parts[1::2]) if scope.strip() not in ("global", "system")}
        if any("=" in name for name in names):       # git would read such a switch in another way
            raise ValueError(both("This repository has strange settings of its own, so I do not read it.", "Repositori ini punya setelan sendiri yang aneh, jadi tidak saya baca."))
        return [s for name in sorted(names) for s in ("-c", f"filter.{name}.clean=", "-c", f"filter.{name}.smudge=", "-c", f"filter.{name}.process=", "-c", f"filter.{name}.required=false")]

    async def _status(self, folder):
        found = {"branch": "", "upstream": "", "ahead": 0, "behind": 0, "born": True, "changed": [], "staged": [], "new": [], "conflicts": [], "deleted": []}
        parts = (await self.git(folder, "status", "--porcelain=v2", "--branch", "-z")).split("\0")
        while parts:
            line = parts.pop(0).lstrip("\n")
            if line.startswith("# branch.head "):
                found["branch"] = line[14:]
            elif line.startswith("# branch.oid "):
                found["born"] = "(initial)" not in line
            elif line.startswith("# branch.upstream "):
                found["upstream"] = line[18:]
            elif line.startswith("# branch.ab "):
                found["ahead"], found["behind"] = (abs(int(n)) for n in line[12:].split())
            elif line.startswith("? "):
                found["new"].append(line[2:])
            elif line[:2] in ("1 ", "2 ", "u "):
                path = line.split(" ", {"1": 8, "2": 9, "u": 10}[line[0]])[-1]
                if line[0] == "2":
                    parts.pop(0)                     # the name that it had before
                found["conflicts" if line[0] == "u" else "changed"].append(path)
                if line[0] != "u" and line[2] != ".":
                    found["staged"].append(path)
                if "D" in line[2:4]:
                    found["deleted"].append(path)
        return found

    async def _branch(self, folder, name):
        s = await self._status(folder)
        if s["branch"] == "(detached)":
            commit = await self.git(folder, "rev-parse", "--short", "HEAD")
            return both(f"{name} is on no branch, but at the commit {commit}.", f"{name} tidak di branch mana pun, tapi di commit {commit}.")
        return both(f"{name} is on the branch {plain(s['branch'])}.", f"{name} ada di branch {plain(s['branch'])}.")

    async def _branches(self, folder, name):
        found = (await self.git(folder, "for-each-ref", "--sort=-committerdate", "--format=%(refname:short)", "refs/heads")).split()
        en, id_ = listed([plain(b) for b in found], 6)
        return both(f"{name} has {many(len(found), 'branch', 'branches')}: {en}." if found else f"{name} has no branches yet.", f"{name} punya {len(found)} branch: {id_}." if found else f"{name} belum punya branch.")

    async def _changes(self, folder, name):
        s, en, id_ = await self._status(folder), [], []
        for key, one, more, kata in (("conflicts", "file has a conflict", "files have conflicts", "berkas konflik"), ("changed", "file is changed", "files are changed", "berkas berubah"), ("new", "is new", "are new", "baru")):
            if s[key]:
                e, i = listed([plain(f, 60) for f in s[key]], 3)
                en.append(f"{len(s[key])} {one if len(s[key]) == 1 else more}: {e}")
                id_.append(f"{len(s[key])} {kata}: {i}")
        if not en:
            return both(f"Nothing is changed in {name}. Everything is committed.", f"Tidak ada yang berubah di {name}. Semuanya sudah di-commit.")
        if s["changed"]:
            en.append("nothing is staged yet" if not s["staged"] else "all of it is staged" if len(s["staged"]) == len(s["changed"]) and not s["new"] else f"{len(s['staged'])} staged")
            id_.append("belum ada yang di-stage" if not s["staged"] else "semuanya sudah di-stage" if len(s["staged"]) == len(s["changed"]) and not s["new"] else f"{len(s['staged'])} sudah di-stage")
        return both(f"In {name} " + "; ".join(en) + ".", f"Di {name} " + "; ".join(id_) + ".")

    async def _size(self, folder, name):
        s = await self._status(folder)
        out = await self.git(folder, "diff", "--no-ext-diff", "--no-textconv", "--numstat", *(["HEAD"] if s["born"] else ["--cached"]))
        rows = [line.split("\t", 2) for line in out.splitlines() if line.count("\t") > 1]
        plus, minus = (sum(int(r[i]) for r in rows if r[i].isdigit()) for i in (0, 1))
        new = (f" {many(len(s['new']), 'new file is', 'new files are')} not counted." if s["new"] else "", f" {len(s['new'])} berkas baru tidak dihitung." if s["new"] else "")
        if not rows:
            return both(f"Nothing is changed in {name}.{new[0]}", f"Tidak ada yang berubah di {name}.{new[1]}")
        return both(f"Your change in {name} is {many(len(rows), 'file')}: {many(plus, 'line')} added and {minus:,} removed.{new[0]}", f"Perubahan di {name} ada {len(rows)} berkas: {dots(plus)} baris ditambah dan {dots(minus)} dihapus.{new[1]}")

    async def _log(self, folder, *arguments):
        try:
            out = await self.git(folder, "log", "--format=%h%x1f%an%x1f%ct%x1f%s", *arguments)
        except OSError as e:
            if "does not have any commits" in str(getattr(e, "output", "")) + str(e):
                return []
            raise
        return [line.split("\x1f", 3) for line in out.splitlines() if line.count("\x1f") == 3]

    async def _commits(self, folder, name, about):
        found = await self._log(folder, f"--max-count={max(1, min(20, int(about or 1)))}", "HEAD")
        if not found:
            return both(f"{name} has no commits yet.", f"{name} belum punya commit.")
        if len(found) == 1:
            _, who, when, title = found[0]
            return both(f"The last commit in {name} is “{plain(title)}”, by {plain(who, 40)}, {ago(when)[0]}.", f"Commit terakhir di {name}: “{plain(title)}”, oleh {plain(who, 40)}, {ago(when)[1]}.")
        titles = "; ".join(f"“{plain(c[3], 70)}”" for c in found)
        return both(f"The last {len(found)} commits in {name}, the newest first: {titles}.", f"{len(found)} commit terakhir di {name}, dari yang terbaru: {titles}.")

    async def _count(self, folder, name):
        count = int(await self.git(folder, "rev-list", "--count", "HEAD") or 0)
        return both(f"{name} has {many(count, 'commit')} on this branch.", f"{name} punya {dots(count)} commit di branch ini.")

    async def _day(self, folder, name, about):
        today = datetime.now().replace(hour=0, minute=0, second=0, microsecond=0)
        start, end = {"yesterday": (today - timedelta(days=1), today), "week": (today - timedelta(days=today.weekday()), today + timedelta(days=1))}.get(about, (today, today + timedelta(days=1)))
        # git stops at the first commit that is too old, and dates need not be in order: so they are compared here as well.
        found = [c for c in await self._log(folder, f"--since={int((start - timedelta(days=1)).timestamp())}", "HEAD") if start.timestamp() <= int(c[2]) < end.timestamp()]
        en, id_ = {"yesterday": ("yesterday", "kemarin"), "week": ("this week", "minggu ini")}.get(about, ("today", "hari ini"))
        if not found:
            return both(f"There are no commits in {name} from {en}.", f"Tidak ada commit di {name} {id_}.")
        titles = "; ".join(f"“{plain(c[3], 70)}”" for c in found[:5])
        more = (f"; and {len(found) - 5} more", f"; dan {len(found) - 5} lagi") if len(found) > 5 else ("", "")
        return both(f"{many(len(found), 'commit')} in {name} {en}: {titles}{more[0]}.", f"{len(found)} commit di {name} {id_}: {titles}{more[1]}.")

    async def _who(self, folder, name, about):
        top = await self.git(folder, "rev-parse", "--show-toplevel")
        files, want = (await self.git(top, "ls-files", "-z")).split("\0"), about.lower().removeprefix("./")
        fits = [f for f in files if f.lower() == want or f.lower().endswith("/" + want)] or [f for f in files if os.path.splitext(os.path.basename(f))[0].lower() == want]
        if not fits:
            return both(f"git knows no file called {plain(about)} in {name}.", f"git tidak mengenal berkas {plain(about)} di {name}.")
        file = min(fits, key=lambda f: (f.count("/"), f))
        found = await self._log(top, "--max-count=1", "HEAD", "--", file)
        if not found:
            return both(f"{plain(file)} is not committed yet.", f"{plain(file)} belum di-commit.")
        _, who, when, title = found[0]
        return both(f"{plain(file)} was last changed by {plain(who, 40)}, {ago(when)[0]}: “{plain(title)}”.", f"{plain(file)} terakhir diubah oleh {plain(who, 40)}, {ago(when)[1]}: “{plain(title)}”.")

    async def _ahead(self, folder, name):
        s = await self._status(folder)
        if not s["upstream"]:
            return both(f"The branch {plain(s['branch'])} has not been pushed yet, or follows no branch on a server.", f"Branch {plain(s['branch'])} belum di-push, atau tidak mengikuti branch di server.")
        a, b, up = s["ahead"], s["behind"], plain(s["upstream"])
        if not a and not b:
            return both(f"{name} is level with {up}, as of the last fetch. There is nothing to push.", f"{name} sama dengan {up}, menurut fetch terakhir. Tidak ada yang perlu di-push.")
        en = " and ".join(t for t in (f"{many(a, 'commit')} ahead of {up}" if a else "", f"{many(b, 'commit')} behind" + ("" if a else f" {up}") if b else "") if t)
        id_ = " dan ".join(t for t in (f"{a} commit belum di-push ke {up}" if a else "", f"ketinggalan {b} commit" + ("" if a else f" dari {up}") if b else "") if t)
        return both(f"{name} is {en}, as of the last fetch.", f"{name}: {id_}, menurut fetch terakhir.")

    async def _conflicts(self, folder, name):
        found = (await self._status(folder))["conflicts"]
        en, id_ = listed([plain(f, 60) for f in found], 5)
        return both(f"{many(len(found), 'file has', 'files have')} conflicts: {en}." if found else f"There are no conflicts in {name}.", f"{len(found)} berkas konflik: {id_}." if found else f"Tidak ada konflik di {name}.")

    async def _stash(self, folder, name):
        found = [line.split("\x1f", 1) for line in (await self.git(folder, "stash", "list", "--format=%ct%x1f%gs")).splitlines() if "\x1f" in line]
        if not found:
            return both(f"The stash of {name} is empty.", f"Stash di {name} kosong.")
        when, title = found[0]
        return both(f"{many(len(found), 'stash is', 'stashes are')} put away in {name}. The newest is “{plain(title)}”, {ago(when)[0]}.", f"Ada {len(found)} stash di {name}. Yang terbaru “{plain(title)}”, {ago(when)[1]}.")

    async def _tag(self, folder, name):
        found = (await self.git(folder, "for-each-ref", "--sort=-creatordate", "--count=1", "--format=%(refname:short)%1f%(creatordate:unix)", "refs/tags")).split("\x1f")
        if len(found) < 2:
            return both(f"{name} has no tags.", f"{name} tidak punya tag.")
        return both(f"The newest tag in {name} is {plain(found[0])}, {ago(found[1])[0]}.", f"Tag terbaru di {name}: {plain(found[0])}, {ago(found[1])[1]}.")

    async def _remote(self, folder, name):
        out = await self._printed("git", "-C", folder, "--no-pager", "config", "--get-regexp", r"^remote\..*\.url$")
        found = [(line.split(" ", 1)[0][7:-4], re.sub(r"(?<=//)[^/@]*@", "", line.split(" ", 1)[1])) for line in out.splitlines() if " " in line]     # without a name or a key that is in the address
        en, id_ = listed([f"{plain(n, 40)} is {plain(a)}" for n, a in found])
        return both(f"In {name} {en}." if found else f"{name} has no remote.", f"Di {name} {id_.replace(' is ', ' adalah ')}." if found else f"{name} tidak punya remote.")

    # Changing things: each is shown, and asked for

    async def _ask(self, folder, *arguments):
        return await self.tools.call("project_run", {"command": shlex.join(arguments), "folder": folder})

    async def _do(self, folder, name, what):
        at, command = root(folder) or folder, None
        while not command and at not in (os.path.realpath(os.path.expanduser("~")), "/"):       # a folder inside the project knows less than its parents
            command = await self._in_thread(command_for, at, what)
            if not command:
                if os.path.exists(os.path.join(at, ".git")):
                    break
                at = os.path.dirname(at)
        if not command:
            en, id_ = {"tests": ("how its tests are run", "cara menjalankan tesnya"), "build": ("how it is built", "cara mem-build-nya"), "lint": ("a linter for it", "linter untuknya"), "format": ("a formatter for it", "formatter untuknya")}[what]
            return both(f"I do not see {en} in {name}.", f"Saya tidak menemukan {id_} di {name}.")
        program = os.path.join(at, command[0]) if "/" in command[0] else shutil.which(command[0])
        if not program or not os.path.exists(program):
            return both(f"{command[0]} is needed for that, and it is not installed.", f"Untuk itu perlu {command[0]}, dan belum terpasang.")
        return await self._ask(at, *command)

    async def _commit(self, folder, name, about, more):
        s = await self._status(folder)
        if s["conflicts"]:
            return both(f"{many(len(s['conflicts']), 'file has', 'files have')} conflicts. They come first.", f"{len(s['conflicts'])} berkas masih konflik. Selesaikan dulu.")
        if not s["changed"]:
            return both("There is nothing to commit." if not s["new"] else "Only new files are there, and git does not know them yet. Add them first with git add.", "Tidak ada yang perlu di-commit." if not s["new"] else "Yang ada hanya berkas baru yang belum dikenal git. Tambahkan dulu dengan git add.")
        message = plain(about, 500)
        if not message:
            return both("What shall the message be? Say: commit with the message, and then the message.", "Apa pesannya? Katakan: commit dengan pesan, lalu pesannya.")
        said = await self._ask(folder, "git", "commit", *([] if s["staged"] else ["--all"]), f"--message={message[:1].upper() + message[1:]}")
        if more == "push" and not said.startswith("git "):
            pushed = await self._push(folder, name)
            return both(f"{said} {pushed}", f"Sudah di-commit. {TOLD.get(pushed, pushed)}")
        return said

    async def _push(self, folder, name):
        s = await self._status(folder)
        if s["branch"] == "(detached)":
            return both("You are on no branch, so there is nothing to push.", "Tidak sedang di branch mana pun, jadi tidak ada yang bisa di-push.")
        if s["upstream"]:
            return await self._ask(folder, "git", "push") if s["ahead"] else both("There is nothing to push.", "Tidak ada yang perlu di-push.")
        remotes = (await self.git(folder, "remote")).split()
        if not remotes:
            return both(f"{name} has no remote to push to.", f"{name} tidak punya remote untuk push.")
        return await self._ask(folder, "git", "push", "--set-upstream", "origin" if "origin" in remotes else remotes[0], s["branch"])

    async def _pull(self, folder, name):
        if not (await self._status(folder))["upstream"]:
            return both("This branch follows no branch on a server.", "Branch ini tidak mengikuti branch di server.")
        return await self._ask(folder, "git", "pull", "--ff-only")

    async def _fetch(self, folder, name):
        return await self._ask(folder, "git", "fetch")

    async def _stash_changes(self, folder, name):
        if not (await self._status(folder))["changed"]:
            return both("There is nothing to put away.", "Tidak ada yang perlu disisihkan.")
        return await self._ask(folder, "git", "stash")

    async def _switch(self, folder, name, about):
        found = (await self.git(folder, "for-each-ref", "--format=%(refname:short)", "refs/heads", "refs/remotes")).split()
        local = set((await self.git(folder, "for-each-ref", "--format=%(refname:short)", "refs/heads")).split())
        names = list(dict.fromkeys([b if b in local else b.split("/", 1)[1] for b in found if b in local or "/" in b and not b.endswith("/HEAD")]))
        bare = lambda text: re.sub(r"[^a-z0-9]|slash|dash", "", text.lower())
        fits = [b for b in names if b == about] or [b for b in names if bare(b) == bare(about)]
        if len(fits) != 1:
            return both(f"There is no branch called {plain(about)} in {name}.", f"Tidak ada branch bernama {plain(about)} di {name}.")
        return await self._ask(folder, "git", "switch", fits[0])

    async def _new_branch(self, folder, name, about):
        branch = re.sub(r"\s*\b(?:slash)\b\s*", "/", about.strip())
        branch = re.sub(r"\s+", "-", branch)
        if not re.fullmatch(BRANCH, branch) or re.search(r"\.\.|//|@\{|\.lock$|[/.]$|^/", branch):
            return both(f"{plain(about)} cannot be the name of a branch.", f"{plain(about)} tidak bisa menjadi nama branch.")
        return await self._ask(folder, "git", "switch", "--create", branch)

    async def project_run(self, command, folder):
        """Runs what was shown, in the folder that was shown, without a shell."""
        arguments, git = checked(command, folder), command.startswith("git ")
        limit = 120 if git else 900
        try:
            code, out = 0, await self.run("env", f"--chdir={folder}", "--", *arguments, timeout=limit, limit=8_000_000)
        except OSError as e:
            if not hasattr(e, "code"):
                if "too long" in str(e):
                    return both(f"It was not ready after {limit // 60} minutes, so I stopped it.", f"Belum selesai setelah {limit // 60} menit, jadi saya hentikan.")
                raise
            code, out = e.code, e.output
        if not git:
            return summary(out, code, bool(re.search(r"\btest\b|pytest|unittest|ctest|\bcheck$", command.replace("ruff check", ""))))
        if code:
            why = next((line for line in out.splitlines() if re.match(r"(?:error|fatal|! |CONFLICT|hint: Updates)", line.strip())), next((line for line in reversed(out.splitlines()) if line.strip()), ""))
            return both(f"git could not do it: {plain(why, 160)}", f"git tidak bisa melakukannya: {plain(why, 160)}")
        en, id_ = {"commit": ("It is committed.", "Sudah di-commit."), "push": ("It is pushed.", "Sudah di-push."), "pull": ("It was up to date already.", "Memang sudah yang terbaru.") if "up to date" in out else ("The new commits are here.", "Commit baru sudah diambil."),
                   "fetch": ("It is fetched.", "Sudah di-fetch."), "stash": ("Your changes are in the stash. git stash pop brings them back.", "Perubahan disimpan di stash. git stash pop mengembalikannya."), "switch": (f"You are on {plain(arguments[-1])} now.", f"Sekarang di {plain(arguments[-1])}.")}[arguments[1]]
        return both(en, id_)

    # Files and code

    async def _files(self, folder):
        """The paths of all files that belong to the project, without those that git ignores."""
        try:
            found = [f for f in (await self.git(folder, "ls-files", "-z", "--cached", "--others", "--exclude-standard")).split("\0") if f]
        except (OSError, ValueError):
            found = await self._in_thread(_walk, folder)
        return [os.path.join(folder, f) for f in dict.fromkeys(found)]

    async def _biggest(self, folder, name):
        found = await self._in_thread(lambda files: sorted(((os.lstat(f).st_size, f) for f in files if os.path.isfile(f) and not os.path.islink(f)), reverse=True), await self._files(folder))
        if not found:
            return both(f"There are no files in {name}.", f"Tidak ada berkas di {name}.")
        en, id_ = listed([f"{plain(os.path.relpath(f, folder), 70)} with {size(s)}" for s, f in found[:5]], 5)
        return both(f"The biggest files in {name}: {en}.", f"Berkas terbesar di {name}: {comma_sizes(id_)}.")

    async def _lines(self, folder, name):
        found = await self._in_thread(_count, await self._files(folder))
        if not found:
            return both(f"I see no code in {name}.", f"Tidak ada kode di {name}.")
        order = sorted(found.items(), key=lambda item: -item[1][0])
        total, files = sum(v[0] for v in found.values()), sum(v[1] for v in found.values())
        en, _ = listed([f"{k} {v[0]:,}" for k, v in order], 5)
        _, id_ = listed([f"{k} {dots(v[0])}" for k, v in order], 5)
        return both(f"{name} has {many(total, 'line')} in {many(files, 'file')}: {en}.", f"{name} punya {dots(total)} baris di {dots(files)} berkas: {id_}.")

    async def _version(self, folder, name):
        folder, found = root(folder) or folder, None
        for file, *keys in (("Cargo.toml", ("package", "version"), ("workspace", "package", "version")), ("package.json", ("version",)), ("pyproject.toml", ("project", "version"), ("tool", "poetry", "version"))):
            found = found or next((v for v in (_inner(_table(folder, file), *k) for k in keys) if isinstance(v, str)), None)
        m = re.search(r"^pkgver=['\"]?([\w.+~]+)", _read(folder, "PKGBUILD"), re.M) or re.search(r"(?is)\bproject\s*\([^)]*?\bversion\s*:?\s*['\"]?([\d.]+)", _read(folder, "CMakeLists.txt") + _read(folder, "meson.build"))
        found = found or (m[1] if m else None)
        return both(f"{name} is at version {plain(found, 40)}." if found else f"{name} does not say its version in its project file.", f"{name} versi {plain(found, 40)}." if found else f"{name} tidak menuliskan versinya di berkas proyek.")

    async def _dependencies(self, folder, name):
        folder = root(folder) or folder
        cargo, node, python = _table(folder, "Cargo.toml"), _table(folder, "package.json"), _table(folder, "pyproject.toml")
        found = [*(_inner(cargo, "dependencies") or {}), *(_inner(node, "dependencies") or {}), *(re.split(r"[\s<>=!~;\[(@]", d, maxsplit=1)[0] for d in _inner(python, "project", "dependencies") or [] if isinstance(d, str)), *(k for k in _inner(python, "tool", "poetry", "dependencies") or {} if k != "python")]
        found += [] if found else [line.split(" ")[0] for line in re.findall(r"^\s*(?:require )?([\w.-]+\.[\w./-]+ v\S+)(?! *// indirect)\s*$", _read(folder, "go.mod"), re.M)]
        found += [] if found else [m for m in re.findall(r"^([A-Za-z][\w.-]*)", _read(folder, "requirements.txt"), re.M)]
        dev = [*(_inner(cargo, "dev-dependencies") or {}), *(_inner(node, "devDependencies") or {})]
        en, id_ = listed([plain(str(d), 50) for d in found], 8)
        extra = (f" {many(len(dev), 'more is', 'more are')} only for development.", f" {len(dev)} lagi hanya untuk pengembangan.") if dev else ("", "")
        return both((f"{name} uses {many(len(found), 'library', 'libraries')}: {en}." if found else f"{name} names no libraries that it uses.") + extra[0], (f"{name} memakai {len(found)} pustaka: {id_}." if found else f"{name} tidak menyebut pustaka yang dipakai.") + extra[1])

    async def _scripts(self, folder, name):
        folder = root(folder) or folder
        found = [*(f"{s}" for s in _scripts(folder)), *(f"make {t}" for t in dict.fromkeys(_targets(folder)))]
        en, id_ = listed([plain(f, 40) for f in found], 10)
        return both(f"In {name} you can run: {en}." if found else f"{name} has no scripts in package.json and no Makefile.", f"Di {name} yang bisa dijalankan: {id_}." if found else f"{name} tidak punya skrip di package.json maupun Makefile.")

    async def _search_for(self, folder, *arguments):
        """[(path, line, text)]. What is looked for stands behind its option, and never where an option could stand."""
        if shutil.which("rg"):
            out = await self._printed("rg", "--no-config", "--color=never", "--no-heading", "--line-number", "--null", "--sort=path", "--max-columns=400", "--max-columns-preview", "--glob=!*.min.*", "--glob=!*.lock", *arguments, "--", folder, timeout=20)
        else:
            out = await self._printed("grep", "-rnIZE", "--color=never", *(f"--exclude-dir={d}" for d in (".git", *SKIPPED)), *arguments, "--", folder, timeout=20)
        found = [(os.path.relpath(path, folder), *rest.split(":", 1)) for path, _, rest in (line.partition("\0") for line in out.splitlines()) if ":" in rest]
        return [(p, int(n), t) for p, n, t in found if n.isdigit()]

    def _places(self, found, most=4):
        return listed([f"{plain(p, 70)} line {n}" for p, n, _ in found], most)[0], listed([f"{plain(p, 70)} baris {n}" for p, n, _ in found], most)[1]

    async def _defined(self, folder, name, about):
        last = re.escape(re.split(r"\.|::", about)[-1]).replace("\\-", "-")
        words = r"(def|class|fn|func|function|struct|enum|trait|interface|type|const|let|var|val|static|macro_rules!|mod|module|namespace|record|object|union|typedef|property|signal)"
        patterns = [rf"(^|[^[:alnum:]_]){words}[[:space:]]+(\([^)]*\)[[:space:]]*)?{last}([^[:alnum:]_]|$)", rf"^[[:space:]]*(export[[:space:]]+)?(self\.)?{last}[[:space:]]*(:[^=]*)?(=[^=>]|:=)", rf"^[[:space:]]*{last}[[:space:]]*\(\)[[:space:]]*\{{", rf"^#define[[:space:]]+{last}([^[:alnum:]_]|$)",
                    rf"^[[:alpha:]_][[:alnum:]_ *&:<>,]*[ *&]{last}[[:space:]]*\([^;]*$", rf"(^|[[:space:]])property[[:space:]]+[[:alnum:]_.<>]+[[:space:]]+{last}([^[:alnum:]_]|$)"]
        found = await self._search_for(folder, *(f"--regexp={p}" for p in patterns))
        found = [f for f in found if not re.match(r"\s*(?:return|else|throw|await|#(?!define)|//|\*)", f[2])]
        if not found:
            return both(f"I do not see where {plain(about)} is defined in {name}.", f"Saya tidak menemukan definisi {plain(about)} di {name}.")
        en, id_ = self._places(found)
        return both(f"{plain(about)} is defined in {en}.", f"{plain(about)} didefinisikan di {id_}.")

    async def _used(self, folder, name, about):
        found = await self._search_for(folder, "--word-regexp", "--fixed-strings" if shutil.which("rg") else "-F", f"--regexp={about}") if shutil.which("rg") else await self._search_for(folder, "--word-regexp", f"--regexp={re.escape(about)}")
        return self._found(found, about, name)

    async def _search(self, folder, name, about):
        found = await self._search_for(folder, "--ignore-case", *(["--fixed-strings", f"--regexp={about}"] if shutil.which("rg") else [f"--regexp={re.sub(r'([.^$*+?{}()|[\]\\])', r'\\\1', about)}"]))
        return self._found(found, about, name)

    def _found(self, found, about, name):
        if not found:
            return both(f"I do not find “{plain(about)}” in {name}.", f"“{plain(about)}” tidak ada di {name}.")
        files, (en, id_) = len({f[0] for f in found}), self._places(found, 3)
        return both(f"“{plain(about)}” is on {many(len(found), 'line')} in {many(files, 'file')}: {en}.", f"“{plain(about)}” ada di {dots(len(found))} baris dalam {dots(files)} berkas: {id_}.")

    async def _todo(self, folder, name):
        found = await self._search_for(folder, "--word-regexp", "--regexp=(TODO|FIXME|XXX|HACK)")
        if not found:
            return both(f"There are no TODOs in {name}.", f"Tidak ada TODO di {name}.")
        notes = "; ".join(f"{plain(p, 60)} line {n}, “{plain(re.split(r'(?:TODO|FIXME|XXX|HACK)(?:\([^)]*\))?:? ?', t, maxsplit=1)[-1], 70)}”" for p, n, t in found[:3])
        return both(f"{many(len(found), 'TODO is', 'TODOs are')} in {many(len({f[0] for f in found}), 'file')}. The first: {notes}.", f"Ada {len(found)} TODO di {len({f[0] for f in found})} berkas. Yang pertama: {notes.replace(' line ', ' baris ')}.")

    # ---- The machine

    async def machine(self, what, about="", more=""):
        if what not in ("kernel", "uptime", "version", "path", "installed"):     # these are numbers and names that the user has said
            from .tools import PRIVATE
            self.tools.seen.add(PRIVATE)
        return await getattr(self, "_" + what + "_")(*([about] if what in ("port", "top", "service", "errors", "folder", "largest", "version", "owner", "installed", "package", "path") else []))

    async def _sockets(self):
        """[(port, protocol, address, [(program, process)])] of everything that listens."""
        found = []
        for line in (await self.run("ss", "-H", "-l", "-n", "-p", "-t", "-u", limit=400_000)).splitlines():
            part = line.split(None, 6)
            if len(part) > 4 and part[4].rpartition(":")[2].isdigit():
                found.append((int(part[4].rpartition(":")[2]), part[0], part[4].rpartition(":")[0], re.findall(r'\("([^"]*)",pid=(\d+)', line)))
        return found

    async def _port_(self, about):
        here = [s for s in await self._sockets() if s[0] == int(about)]
        if not here:
            return both(f"Nothing listens on port {about}. It is free.", f"Tidak ada yang memakai port {about}. Port itu kosong.")
        names = list(dict.fromkeys(f"{plain(p, 40)} (process {n})" for s in here for p, n in s[3]))
        en, id_ = listed(names, 3)
        outside = any(s[2].strip("[]").split("%")[0] not in ("127.0.0.1", "::1", "127.0.0.53", "127.0.0.54", "::ffff:127.0.0.1") for s in here)
        reach = (", and other computers can reach it unless the firewall stops them", ", dan bisa dijangkau komputer lain kalau tidak ditahan firewall") if outside else (", for this computer only", ", hanya untuk komputer ini")
        return both(f"{en if names else 'A program of the system or of another user'} listens on port {about}{reach[0]}.", f"{id_.replace('(process', '(proses') if names else 'Program milik sistem atau pengguna lain'} memakai port {about}{reach[1]}.")

    async def _ports_(self):
        found = {}
        for port, kind, _, who in await self._sockets():
            if kind == "tcp":
                found.setdefault(port, set()).update(p for p, _ in who)
        en, id_ = listed([f"{port}" + (f" ({', '.join(sorted(plain(w, 30) for w in who))})" if who else "") for port, who in sorted(found.items())], 10)
        return both(f"{many(len(found), 'port is', 'ports are')} open: {en}." if found else "No port is open.", f"{len(found)} port terbuka: {id_}." if found else "Tidak ada port yang terbuka.")

    async def _top_(self, about):
        if about == "memory":
            found = await self._in_thread(_memory)
            en = [f"{plain(n, 40)} with {size(s)}" for n, s in found]
            return both(f"{en[0]} uses the most memory. Then {listed(en[1:4])[0]}.", f"Yang paling banyak memakai memori: {comma_sizes(listed(en[:4])[1])}.")
        before, start = await self._in_thread(_ticks), time.monotonic()
        await asyncio.sleep(0.8)
        after, seconds = await self._in_thread(_ticks), time.monotonic() - start
        use = Counter()
        for process, (name, ticks) in after.items():
            if process in before and before[process][0] == name:
                use[name] += ticks - before[process][1]
        share = [(n, t / os.sysconf("SC_CLK_TCK") / seconds * 100 / (os.cpu_count() or 1)) for n, t in use.most_common(3) if t]
        if not share or share[0][1] < 1:
            return both("No program keeps the processor busy right now.", "Saat ini tidak ada program yang membebani prosesor.")
        en = [f"{plain(n, 40)} with {max(1, round(s))} percent" for n, s in share]
        return both(f"{en[0]} uses the processor most right now." + (f" Then {listed(en[1:])[0]}." if en[1:] else ""), f"Yang paling membebani prosesor sekarang: {listed([e.replace(' with ', ' dengan ').replace('percent', 'persen') for e in en])[1]}.")

    async def _unit(self, about):
        """What systemd knows of a service, of the system or of the user: (properties, for the user)."""
        if not re.fullmatch(r"(?!-)[\w@.:-]{1,100}", about):
            raise ValueError(both(f"{plain(about)} is not the name of a service.", f"{plain(about)} bukan nama layanan."))
        unit, last = about if re.search(r"\.(?:service|socket|timer|target|mount)$", about) else about + ".service", ({}, False)
        for user in (False, True):
            out = await self.run("systemctl", *(["--user"] if user else []), "show", "--property=Id,LoadState,ActiveState,SubState,Result,ActiveEnterTimestamp,UnitFileState", "--timestamp=unix", "--", unit)
            found = dict(line.split("=", 1) for line in out.splitlines() if "=" in line)
            if found.get("LoadState") == "loaded":
                return found, user
            last = last if last[0] else (found, False)
        return last

    async def _service_(self, about):
        found, _ = await self._unit(about)
        name = plain(about.removesuffix(".service"), 60)
        if found.get("LoadState") != "loaded":
            return both(f"There is no service called {name} here.", f"Tidak ada layanan bernama {name} di sini.")
        since = re.fullmatch(r"@(\d+)", found.get("ActiveEnterTimestamp", ""))
        since = (f" since {span(time.time() - int(since[1]))[0]}", f" sejak {span(time.time() - int(since[1]))[1]} yang lalu") if since and int(since[1]) else ("", "")
        en, id_ = {"active": (f"{name} is running{since[0].replace(' since ', ', for ')}." if found.get("SubState") == "running" else f"{name} is active{since[0].replace(' since ', ', for ')}.", f"{name} berjalan{since[1]}." if found.get("SubState") == "running" else f"{name} aktif{since[1]}."),
                   "failed": (f"{name} has failed ({plain(found.get('Result', ''), 40)}).", f"{name} gagal ({plain(found.get('Result', ''), 40)})."), "activating": (f"{name} is starting.", f"{name} sedang dimulai."), "deactivating": (f"{name} is stopping.", f"{name} sedang berhenti.")}.get(
                       found.get("ActiveState"), (f"{name} is not running.", f"{name} tidak berjalan."))
        starts = {"enabled": (" It starts with the computer.", " Dimulai bersama komputer."), "disabled": ("", "") if found.get("ActiveState") == "active" else (" It is not set to start with the computer.", " Tidak diatur untuk mulai bersama komputer.")}.get(found.get("UnitFileState"), ("", ""))      # one that runs may have been started by its socket
        return both(en + starts[0], id_ + starts[1])

    async def _failed_(self):
        found = []
        for user in ([], ["--user"]):
            out = await self.run("systemctl", *user, "list-units", "--state=failed", "--plain", "--no-legend", "--no-pager")
            found += [line.split()[0] for line in out.splitlines() if line.split()]
        en, id_ = listed([plain(f.removesuffix(".service"), 60) for f in found], 6)
        return both(f"{many(len(found), 'service has', 'services have')} failed: {en}." if found else "No service has failed.", f"{len(found)} layanan gagal: {id_}." if found else "Tidak ada layanan yang gagal.")

    async def _errors_(self, about=""):
        which, user = [], []
        if about:
            found, of_user = await self._unit(about)
            if found.get("LoadState") != "loaded":
                return both(f"There is no service called {plain(about)} here.", f"Tidak ada layanan bernama {plain(about)} di sini.")
            which, user = [f"--unit={found.get('Id') or about}"], ["--user"] if of_user else []
        out = await self._printed("journalctl", *user, "--no-pager", "--quiet", "--boot", "--priority=err", "--lines=200", "--output=json", "--output-fields=MESSAGE,SYSLOG_IDENTIFIER,_COMM", *which)
        found = []
        for line in out.splitlines():
            try:
                entry = json.loads(line)
            except ValueError:
                continue
            if isinstance(entry.get("MESSAGE"), str):
                found.append((int(entry.get("__REALTIME_TIMESTAMP", 0)) // 10 ** 6, entry.get("SYSLOG_IDENTIFIER") or entry.get("_COMM") or "", plain(entry["MESSAGE"], 90)))
        name = plain(about.removesuffix(".service"), 60)
        if not found:
            return both(f"There are no errors of {name} in the journal since the computer started." if name else "There are no errors in the journal since the computer started.", f"Tidak ada error dari {name} di jurnal sejak komputer menyala." if name else "Tidak ada error di jurnal sejak komputer menyala.")
        newest = list(dict.fromkeys((who, text) for _, who, text in reversed(found)))[:2]
        said = "; ".join(f"{plain(who, 40) + ': ' if who and not name else ''}{text.rstrip('.')}" for who, text in newest)
        return both(f"The last error{' of ' + name if name else ''} was {ago(found[-1][0])[0]}. The newest first: {said}.", f"Error terakhir{' dari ' + name if name else ''} {ago(found[-1][0])[1]}. Dari yang terbaru: {said}.")

    def _path(self, about):
        """A folder as people say it: "Downloads", "~/code", "unduhan", or the name of a project."""
        known = next((name for name, words in asks.FOLDER.items() if re.fullmatch(rf"(?:{words})(?:ku|nya)?", about.lower())), None)
        if known is not None:
            return os.path.join(os.path.expanduser("~"), known)
        direct = os.path.join(os.path.expanduser("~"), os.path.expanduser(about))
        return os.path.realpath(direct) if os.path.isdir(direct) else find_project(about)

    async def _du(self, folder, *more):
        """du, even where it may not look into every folder."""
        try:
            return await self.run("du", "--block-size=1", "--one-file-system", *more, "--", folder, timeout=40, limit=2_000_000)
        except OSError as e:
            if getattr(e, "code", None) == 1:
                return e.output
            if str(e).endswith("took too long."):
                raise OSError(both(f"{short(folder)} is too big to measure in 40 seconds. Ask about a folder inside it.", f"{short(folder)} terlalu besar untuk diukur dalam 40 detik. Tanyakan folder di dalamnya.")) from None
            raise

    async def _folder_(self, about=""):
        folder = await self._in_thread(self._path, about) if about else await self.where()
        if not folder:
            raise ValueError(both(f"I found no folder called {plain(about)}.", f"Tidak ada folder bernama {plain(about)}."))
        found = re.findall(r"^(\d+)\t", await self._du(folder, "--summarize"), re.M)
        if not found:
            raise OSError("du did not say how big it is.")
        return both(f"{short(folder)} takes {size(int(found[-1]))} on the disk.", f"{short(folder)} memakai {comma(size(int(found[-1])))} di disk.")

    async def _largest_(self, about):
        folder = await self._in_thread(self._path, about)
        if not folder:
            raise ValueError(both(f"I found no folder called {plain(about)}.", f"Tidak ada folder bernama {plain(about)}."))
        rows = [(int(a), b) for a, b in re.findall(r"^(\d+)\t(.+)$", await self._du(folder, "--max-depth=1", "--all"), re.M) if os.path.realpath(b) != os.path.realpath(folder)]
        if not rows:
            return both(f"{short(folder)} is empty.", f"{short(folder)} kosong.")
        en, id_ = listed([f"{plain(os.path.basename(p), 50)} with {size(s)}" for s, p in sorted(rows, reverse=True)[:4]])
        return both(f"Most space in {short(folder)} is taken by {en}.", f"Yang paling banyak memakai tempat di {short(folder)}: {comma_sizes(id_)}.")

    async def _version_(self, about):
        program = TOOLS.get(about.lower())
        if program and shutil.which(program):
            out = await self.run(program, ONE_WORD.get(program, "--version"), timeout=8)
            m = re.search(r"\d+(?:\.\d+)+[\w.+-]*", out)
            if m:
                return both(f"{about} is at version {m[0]}.", f"{about} versi {m[0]}.")
        found = await self._package(about)
        if found:
            return both(f"{about} is at version {found[1]}.", f"{about} versi {found[1]}.")
        return both(f"{plain(about)} is not installed.", f"{plain(about)} tidak terpasang.")

    async def _package(self, about):
        """(name, version) of the installed package of this name, or of the one that brought the program of this name."""
        if not re.fullmatch(r"(?!-)[\w@.+-]{1,100}", about):
            return None
        for query in (["-Q", "--", about.lower()], ["-Qo", "--", shutil.which(about) or shutil.which(about.lower()) or ""]):
            if query[-1]:
                try:
                    found = (await self.run("pacman", *query)).split()
                except OSError as e:
                    if not hasattr(e, "code"):
                        raise
                    continue
                if len(found) > 1:
                    return found[-2], found[-1]
        return None

    async def _installed_(self, about):
        found = await self._package(about)
        if found:
            extra = (f", with the package {found[0]}", f", lewat paket {found[0]}") if found[0] != about.lower() else ("", "")
            return both(f"Yes, {about} {found[1]} is installed{extra[0]}.", f"Ya, {about} {found[1]} sudah terpasang{extra[1]}.")
        path = shutil.which(about) or shutil.which(about.lower())
        if path:
            return both(f"Yes, it is at {short(path)}, but no package brought it.", f"Ya, ada di {short(path)}, tapi bukan dari paket.")
        known = await self._about_package(about.lower())
        return both(f"No, {plain(about)} is not installed." + (f" There is a package of that name, version {known['Version']}." if known else ""), f"Tidak, {plain(about)} belum terpasang." + (f" Ada paket bernama itu, versi {known['Version']}." if known else ""))

    async def _about_package(self, name):
        if not re.fullmatch(r"(?!-)[\w@.+-]{1,100}", name):
            return None
        for query in ("-Qi", "-Si"):
            try:
                out = await self.run("env", "LC_ALL=C", "pacman", query, "--", name)
            except OSError as e:
                if not hasattr(e, "code"):
                    raise
                continue
            found = {k.strip(): v.strip() for k, v in re.findall(r"^(\w[\w ]*?) +: (.*)$", out, re.M)}
            if found.get("Version"):
                return {**found, "here": query == "-Qi"}
        return None

    async def _package_(self, about):
        found = await self._about_package(about.lower())
        if not found:
            return both(f"There is no package called {plain(about)}.", f"Tidak ada paket bernama {plain(about)}.")
        what = plain(found.get("Description", ""), 200).rstrip(".")
        return both(f"{about} {found['Version']}: {what}. It is {'installed' if found['here'] else 'not installed'}.", f"{about} {found['Version']}: {what}. {'Sudah terpasang' if found['here'] else 'Belum terpasang'}.")

    async def _owner_(self, about):
        path = os.path.expanduser(about) if "/" in about else shutil.which(about)
        if not path or not os.path.lexists(path):
            return both(f"I do not find {plain(about)} on this computer.", f"{plain(about)} tidak ada di komputer ini.")
        try:
            found = (await self.run("pacman", "-Qo", "--", path)).split()
        except OSError as e:
            if not hasattr(e, "code"):
                raise
            found = []
        return both(f"{short(path)} belongs to the package {found[-2]} {found[-1]}." if len(found) > 1 else f"No package owns {short(path)}.", f"{short(path)} milik paket {found[-2]} {found[-1]}." if len(found) > 1 else f"{short(path)} bukan milik paket mana pun.")

    async def _path_(self, about):
        path = shutil.which(about) or shutil.which(about.lower())
        return both(f"{about} is {short(path)}." if path else f"There is no program called {plain(about)}.", f"{about} ada di {short(path)}." if path else f"Tidak ada program bernama {plain(about)}.")

    async def _kernel_(self):
        return both(f"This is Linux {os.uname().release}.", f"Ini Linux {os.uname().release}.")

    async def _uptime_(self):
        with open("/proc/uptime") as f:
            seconds = int(float(f.read().split()[0]))
        (d, rest), id_ = divmod(seconds, 86400), []
        for count, word in ((d, "hari"), (rest // 3600, "jam"), (rest % 3600 // 60, "menit")):
            id_ += [f"{count} {word}"] if count else []
        from .state import span as spoken
        return both(f"The computer has been on for {spoken(max(60, seconds // 60 * 60))}.", f"Komputer sudah menyala {' '.join(id_[:2]) or 'kurang dari satu menit'}.")

    async def _address_(self):
        found = []
        for link in json.loads(await self.run("ip", "-j", "-4", "address", "show", "scope", "global") or "[]"):
            found += [f"{a['local']} ({plain(link['ifname'], 20)})" for a in link.get("addr_info", []) if a.get("local")]
        en, id_ = listed(found)
        return both(f"In your network this computer is {en}." if found else "This computer has no address in a network.", f"Di jaringan Anda komputer ini beralamat {id_}." if found else "Komputer ini tidak punya alamat di jaringan.")

    # ---- Conversions

    async def convert(self, how, source="", text="", more=""):
        if source in ("clipboard", "selection"):
            from .tools import PRIVATE
            self.tools.seen.add(PRIVATE)             # as read() does: it may be anything
            try:
                text = await self.run("wl-paste", *(["--primary"] if source == "selection" else []), "--no-newline", "--type", "text", limit=4_000_000)
            except OSError as e:
                if not hasattr(e, "code"):
                    raise
                text = ""
            if not text:
                raise ValueError(both(f"The {source} is empty.", "Papan klip kosong." if source == "clipboard" else "Tidak ada teks yang dipilih."))
        elif source == "file":
            return await self._hash_file(text, more)
        if how == "regex":
            return await self._regex(more, text, source)
        try:
            found = await self._in_thread(CONVERT[how], text, more, source)
        except (KeyError, TypeError, IndexError):    # not from parse()
            raise ValueError("I could not work that out.") from None
        said, out, secret = found if isinstance(found, tuple) else (found, None, False)
        if out is not None:
            await self._copy(out, secret)
        return said

    async def _copy(self, text, secret=False):
        """Into the clipboard. wl-copy stays until something else is copied, so it gets a unit of its own, as an app does (tools.py);
        the text goes there in a file that only the user can read, because everybody can see the arguments of a program."""
        handle, path = tempfile.mkstemp(dir=os.environ.get("XDG_RUNTIME_DIR") or None, prefix="dynio-copy-")
        try:
            with os.fdopen(handle, "w", encoding="utf-8", newline="") as f:
                f.write(text)
            await self.run("systemd-run", "--user", "--quiet", "--collect", "--expand-environment=no", "--slice=app.slice", "--service-type=forking", "--property=ExitType=cgroup", "--property=GuessMainPID=no",
                           f"--property=StandardInput=file:{path}", "--", "wl-copy", "--type", "text/plain", *(["--sensitive"] if secret else []))
        except OSError:
            raise OSError("I could not write to the clipboard.") from None
        finally:
            os.remove(path)

    async def _hash_file(self, name, kind):
        path = os.path.realpath(os.path.join(os.path.expanduser("~"), os.path.expanduser(name)))
        if not os.path.isfile(path):
            from .tools import find_files
            path = next((p for p in await self._in_thread(find_files, name) if os.path.isfile(p)), "")
        if not path:
            raise ValueError(both(f"No file has {plain(name)} in its name.", f"Tidak ada berkas dengan nama {plain(name)}."))

        def digest():
            with open(path, "rb") as f:
                return hashlib.file_digest(f, kind).hexdigest()
        found = await self._in_thread(digest)
        await self._copy(found)
        return both(f"The {HASHES[kind]} of {plain(os.path.basename(path))} begins with {found[:8]}. All of it is in the clipboard.", f"{HASHES[kind]} dari {plain(os.path.basename(path))} diawali {found[:8]}. Lengkapnya ada di papan klip.")

    async def _regex(self, pattern, text, source):
        """In a process of its own, because some patterns never end."""
        code = ("import json,re,sys\ntry: p=re.compile(sys.argv[1],re.M)\nexcept (re.error,OverflowError,RecursionError) as e: print(json.dumps({'wrong':str(e)})); sys.exit()\n"
                "f=[m for m,_ in zip(p.finditer(sys.stdin.read()),range(100000))]\nprint(json.dumps({'count':len(f),'first':f[0][0][:200] if f else '','groups':[g and g[:80] for g in f[0].groups()][:6] if f else []}))")
        try:
            found = json.loads(await self.run(sys.executable, "-I", "-c", code, pattern, text=text, timeout=4))
        except OSError as e:
            if "too long" not in str(e):
                raise
            return both("That pattern takes forever on this text. It goes back and forth too much.", "Pola itu tidak selesai-selesai untuk teks ini. Terlalu banyak mundur-maju.")
        if "wrong" in found:
            return both(f"That is not a regular expression: {plain(found['wrong'])}.", f"Itu bukan regex yang benar: {plain(found['wrong'])}.")
        where = ("the " + source, {"clipboard": "papan klip", "selection": "teks yang dipilih"}.get(source, "")) if source != "text" else ("the text", "teksnya")
        if not found["count"]:
            return both(f"It matches nothing in {where[0]}.", f"Tidak ada yang cocok di {where[1]}.")
        groups = [plain(g or "", 40) for g in found["groups"]]
        return both(f"It matches {'once' if found['count'] == 1 else str(found['count']) + ' times'}. The first is “{plain(found['first'])}”" + (f", with the groups {listed(groups)[0]}." if groups else "."), f"Cocok {found['count']} kali. Yang pertama “{plain(found['first'])}”" + (f", dengan grup {listed(groups)[1]}." if groups else "."))


def comma_sizes(text):
    return re.sub(r"(\d)\.(\d+ [kMGT]?B\b)", r"\1,\2", text).replace(" with ", " dengan ")


def _walk(folder, most=50_000):
    found = []
    for at, inside, files in os.walk(folder):
        inside[:] = [d for d in inside if not d.startswith(".") and d not in SKIPPED]
        found += [os.path.relpath(os.path.join(at, f), folder) for f in files if not f.startswith(".")]
        if len(found) > most:
            break
    return found


def _count(files):
    """{language: [lines, files]}"""
    found = {}
    for path in files[:50_000]:
        kind = LANGUAGES.get(os.path.splitext(path)[1][1:].lower())
        if not kind or os.path.islink(path):
            continue
        try:
            with open(path, "rb") as f:
                data = f.read(20_000_000)
        except OSError:
            continue
        if b"\0" not in data[:8000]:
            entry = found.setdefault(kind, [0, 0])
            entry[0] += data.count(b"\n") + bool(data and not data.endswith(b"\n"))
            entry[1] += 1
    return found


def _program(process):
    """The name of a program: that of its file, since the other one may be cut off or made up."""
    try:
        name = os.path.basename(os.readlink(f"/proc/{process}/exe").removesuffix(" (deleted)"))
    except OSError:
        name = ""
    if re.search(r"[A-Za-z]", name):                 # some programs keep each version in a file with its number
        return name
    with open(f"/proc/{process}/comm", encoding="utf-8", errors="replace") as f:
        return f.read().strip()


def _memory():
    """[(program, bytes)], all its processes together. What they share is counted once where the system tells (PSS)."""
    whole, processes = Counter(), {}
    for p in filter(str.isdigit, os.listdir("/proc")):
        try:
            with open(f"/proc/{p}/statm") as f:
                used = int(f.read().split()[1]) * os.sysconf("SC_PAGE_SIZE")
            name = _program(p)
        except (OSError, IndexError):
            continue
        whole[name] += used
        processes.setdefault(name, []).append((p, used))
    exact = []
    for name, _ in whole.most_common(8):
        total = 0
        for p, used in processes[name]:
            try:
                with open(f"/proc/{p}/smaps_rollup") as f:
                    used = int(re.search(r"^Pss:\s+(\d+)", f.read(), re.M)[1]) * 1024
            except (OSError, TypeError):
                pass
            total += used
        exact.append((name, total))
    return sorted(exact, key=lambda item: -item[1])


def _ticks():
    """{process: (program, the processor time that it has used)}"""
    found = {}
    for p in filter(str.isdigit, os.listdir("/proc")):
        try:
            with open(f"/proc/{p}/stat", encoding="utf-8", errors="replace") as f:
                text = f.read()
            part = text[text.rindex(")") + 2:].split()
            found[p] = _program(p), int(part[11]) + int(part[12])
        except (OSError, IndexError, ValueError):
            continue
    return found


# ---- The conversions themselves: what to say, or (what to say, what goes into the clipboard, whether it is a secret)

HASHES = {"md5": "MD5", "sha1": "SHA-1", "sha224": "SHA-224", "sha256": "SHA-256", "sha384": "SHA-384", "sha512": "SHA-512"}
MONTHS = [("January", "Januari"), ("February", "Februari"), ("March", "Maret"), ("April", "April"), ("May", "Mei"), ("June", "Juni"), ("July", "Juli"), ("August", "Agustus"), ("September", "September"), ("October", "Oktober"), ("November", "November"), ("December", "Desember")]
DAYS = [("Monday", "Senin"), ("Tuesday", "Selasa"), ("Wednesday", "Rabu"), ("Thursday", "Kamis"), ("Friday", "Jumat"), ("Saturday", "Sabtu"), ("Sunday", "Minggu")]


def wrong(english, indonesian):
    return ValueError(both(english, indonesian))


def result(text, label, kata, secret=False):
    """A result that goes into the clipboard, and is said too when it is short."""
    if len(text) <= 60 and "\n" not in text and text.isprintable():
        return both(f"{label}: {text}. It is in the clipboard.", f"{kata}: {text}. Sudah ada di papan klip."), text, secret
    return both(f"{label}: it is in the clipboard, {many(len(text), 'character')} long.", f"{kata}: ada di papan klip, {dots(len(text))} karakter."), text, secret


def _json(text, more, source, minify=False, only=False):
    def once(pairs):
        keys = Counter(k for k, _ in pairs)
        twice.extend(k for k, c in keys.items() if c > 1)
        return dict(pairs)

    def never(word):
        raise wrong(f"That is not valid JSON: it has {word} in it, which JSON does not know.", f"Itu bukan JSON yang benar: ada {word}, yang tidak dikenal JSON.")

    # A number is kept as it is written: 1.10 must not become 1.1, nor a long one lose its end.
    class Number(float):
        def __repr__(self):
            return self.written

    def number_(written):
        n = Number(written)
        n.written = written
        return n
    twice = []
    try:
        found = json.loads(text.removeprefix("\ufeff"), object_pairs_hook=once, parse_constant=never, parse_float=number_, parse_int=int)
    except json.JSONDecodeError as e:
        raise wrong(f"That is not valid JSON. Line {e.lineno}, column {e.colno}: {e.msg}.", f"Itu bukan JSON yang benar. Baris {e.lineno}, kolom {e.colno}: {e.msg}.") from None
    except RecursionError:
        raise wrong("That JSON goes too deep for me.", "JSON itu terlalu dalam untuk saya.") from None
    en, id_ = (f"an object with {many(len(found), 'key')}", f"objek dengan {len(found)} kunci") if isinstance(found, dict) else (f"a list of {many(len(found), 'item')}", f"daftar berisi {len(found)} butir") if isinstance(found, list) else ("a single value", "satu nilai")
    doubt = (f" The key {plain(twice[0], 40)} is there twice, and only the last one counts.", f" Kunci {plain(twice[0], 40)} ada dua kali, dan hanya yang terakhir berlaku.") if twice else ("", "")
    if only or twice:                                # formatting would silently drop a key that is there twice
        return both(f"The JSON is valid: {en}.{doubt[0]}" + ("" if only else " I left it as it is."), f"JSON-nya benar: {id_}.{doubt[1]}" + ("" if only else " Saya biarkan seperti semula."))
    if minify:
        out = _dump(found, None)
        return both(f"The JSON is valid, and on one line in the clipboard now: {many(len(out), 'character')}.", f"JSON-nya benar, dan sekarang satu baris di papan klip: {dots(len(out))} karakter."), out, False
    return both(f"The JSON is valid, {en}. It is formatted in the clipboard.", f"JSON-nya benar, {id_}. Sudah dirapikan di papan klip."), _dump(found, 2), False


def _dump(value, indent, at=0):
    """json.dumps, but with every number as it was written."""
    if isinstance(value, (dict, list)) and value:
        line = "\n" + " " * (at + indent) if indent else ""
        end = "\n" + " " * at if indent else ""
        inner = [(json.dumps(k, ensure_ascii=False) + (": " if indent else ":") if isinstance(value, dict) else "") + _dump(v, indent, at + (indent or 0)) for k, v in (value.items() if isinstance(value, dict) else ((None, v) for v in value))]
        return ("{" if isinstance(value, dict) else "[") + line + ("," + line).join(inner) + end + ("}" if isinstance(value, dict) else "]")
    return value.written if hasattr(value, "written") else json.dumps(value, ensure_ascii=False)


def _encode(text, more, source):
    out = {"base64": lambda: base64.b64encode(text.encode()).decode(), "url": lambda: urllib.parse.quote(text, safe=""), "html": lambda: html.escape(text)}[more]()
    label = {"base64": "Base64", "url": "URL", "html": "HTML"}[more]
    of = f" of “{text}”" if source == "text" and len(text) <= 40 else ""
    return result(out, f"In {label}{of}" if not of else f"The {label} form{of}", f"Dalam {label}" + (f" dari “{text}”" if of else ""))


def _decode(text, more, source):
    if more == "base64":
        bare = re.sub(r"\s+", "", text).replace("-", "+").replace("_", "/").rstrip("=")
        try:
            data = base64.b64decode(bare + "=" * (-len(bare) % 4), validate=True)
        except (binascii.Error, ValueError):
            raise wrong("That is not Base64.", "Itu bukan Base64.") from None
        try:
            out = data.decode()
        except UnicodeDecodeError:
            raise wrong(f"That is Base64, but of {many(len(data), 'byte')} that are no text.", f"Itu Base64, tapi isinya {dots(len(data))} byte yang bukan teks.") from None
    elif more == "url":
        try:
            out = urllib.parse.unquote(text, errors="strict")
        except UnicodeDecodeError:
            raise wrong("The percent signs in that do not make up a text.", "Tanda persen di situ tidak membentuk teks.") from None
    else:
        out = html.unescape(text)
    return result(out, "Decoded", "Hasil dekode")


def _hash(text, more, source):
    out = hashlib.new(more, text.encode(), usedforsecurity=False).hexdigest()
    of = f"“{plain(text, 40)}”" if source == "text" else ""
    weak = (" It is not safe for passwords.", " Tidak aman untuk kata sandi.") if more in ("md5", "sha1") else ("", "")
    return both(f"The {HASHES[more]} of {of or 'the ' + source} begins with {out[:8]}. All of it is in the clipboard.{weak[0]}", f"{HASHES[more]} dari {of or {'clipboard': 'papan klip', 'selection': 'teks yang dipilih'}[source]} diawali {out[:8]}. Lengkapnya ada di papan klip.{weak[1]}"), out, False


def _password(text, more, source):
    length = int(more or 20)
    if not 8 <= length <= 128:
        raise wrong("A password should have 8 to 128 characters.", "Kata sandi sebaiknya 8 sampai 128 karakter.")
    kinds = [string.ascii_lowercase, string.ascii_uppercase, string.digits, "-_.!@#%+="]
    while True:                                      # every password is as likely as any other that has all four kinds in it
        out = "".join(secrets.choice("".join(kinds)) for _ in range(length))
        if all(set(out) & set(k) for k in kinds):
            break
    return both(f"A new password of {length} characters is in the clipboard. I do not show it, and the clipboard history does not keep it.", f"Kata sandi baru {length} karakter ada di papan klip. Saya tidak menampilkannya, dan riwayat papan klip tidak menyimpannya."), out, True


def _secret(text, more, source):
    return both("A new secret of 32 random bytes is in the clipboard, as 64 hexadecimal digits. I do not show it.", "Kunci rahasia baru dari 32 byte acak ada di papan klip, berupa 64 digit heksadesimal. Saya tidak menampilkannya."), secrets.token_hex(32), True


def _uuid(text, more, source):
    out = str(uuid.uuid4())
    return both(f"A new UUID is in the clipboard. It begins with {out[:8]}.", f"UUID baru ada di papan klip. Diawali {out[:8]}."), out, False


def _date(when):
    return f"{DAYS[when.weekday()][0]} {when.day} {MONTHS[when.month - 1][0]} {when.year}", f"{DAYS[when.weekday()][1]} {when.day} {MONTHS[when.month - 1][1]} {when.year}"


def _unix_now(text, more, source):
    out = str(int(time.time()))
    return both(f"Unix time is {out}. It is in the clipboard.", f"Waktu Unix sekarang {out}. Sudah ada di papan klip."), out, False


def _unix_date(text, more, source):
    seconds = int(text) / (1000 if len(text) == 13 else 1)
    here, utc = datetime.fromtimestamp(seconds).astimezone(), datetime.fromtimestamp(seconds, timezone.utc)
    en, id_ = _date(here)
    same = here.utcoffset() == timedelta(0)
    return both(f"{text} is {en} at {here:%H:%M:%S}" + ("" if same else f", or {utc:%H:%M:%S} in UTC") + (", counted in milliseconds." if len(text) == 13 else "."), f"{text} adalah {id_} pukul {here:%H:%M:%S}" + ("" if same else f", atau {utc:%H:%M:%S} UTC") + (", dihitung dalam milidetik." if len(text) == 13 else "."))


def _unix_of(text, more, source):
    when = datetime.fromisoformat(text)
    out, (en, id_) = str(int(when.timestamp())), _date(when)
    zone = " UTC" if when.tzinfo else ""
    return both(f"{en} at {when:%H:%M}{zone} is {out} in Unix time. It is in the clipboard.", f"{id_} pukul {when:%H:%M}{zone} adalah {out} dalam waktu Unix. Sudah ada di papan klip."), out, False


def _week(text, more, source):
    year, week, _ = datetime.fromisoformat(text).isocalendar()
    return both(f"This is week {week} of {year}, as ISO 8601 counts them.", f"Ini minggu ke-{week} tahun {year}, menurut ISO 8601.")


def _base(text, more, source):
    n, to = int(text), int(more)
    minus, n_ = "-" if n < 0 else "", abs(n)
    written = minus + {16: f"0x{n_:X}", 2: f"0b{n_:b}", 8: f"0o{n_:o}", 10: str(n_)}[to]
    if to == 10:
        return both(f"That is {written} in decimal.", f"Itu {written} dalam desimal.")
    return both(f"{text} is {written} in {({16: 'hexadecimal', 2: 'binary', 8: 'octal'})[to]}.", f"{text} adalah {written} dalam {({16: 'heksadesimal', 2: 'biner', 8: 'oktal'})[to]}.")


def _bytes(text, more, source):
    from fractions import Fraction
    of, to = (more.split(" ") + [""])[:2]
    count = Fraction(text) * SIZE[of]
    exact = lambda value: f"{float(value):,.6g}" if value.denominator > 1 and value < 10 ** 6 else f"{int(value):,}" if value.denominator == 1 else f"{float(value):,.2f}"
    if to:
        value = count / SIZE[to]
        about = "about " if Fraction(exact(value).replace(",", "")) != value else ""
        en = f"{exact(Fraction(text))} {SIZED[of]} is {about}{exact(value)} {SIZED[to]}."
        return both(en, re.sub(r"[\d.,]*\d", lambda m: m[0].replace(",", "\0").replace(".", ",").replace("\0", "."), en).replace(" is about ", " adalah sekitar ").replace(" is ", " adalah "))
    two = next((count / s for s in (1024 ** 4, 1024 ** 3, 1024 ** 2, 1024) if count >= s), count)
    name = next((n for s, n in ((1024 ** 4, "TiB"), (1024 ** 3, "GiB"), (1024 ** 2, "MiB"), (1024, "KiB")) if count >= s), "bytes")
    en = f"{exact(Fraction(text))} {SIZED[of]} is {size(float(count))}" + (f", or {float(two):.4g} {name}." if name != "bytes" else ".")
    return both(en, re.sub(r"[\d.,]*\d", lambda m: m[0].replace(",", "\0").replace(".", ",").replace("\0", "."), en).replace(" is ", " adalah ").replace(", or ", ", atau "))


def words_of(text):
    """helloWorld, hello_world and "hello world" are the same two words."""
    text = re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", " ", text)
    return [w for w in re.split(r"[^\w]+|_+", text) if w]


def cased(text, style):
    if style in ("upper", "lower"):
        return getattr(text, style)()
    if style == "title":
        return re.sub(r"[^\W\d_]+(?:['’][^\W\d_]+)?", lambda m: m[0][:1].upper() + m[0][1:].lower(), text)
    words = [w.lower() for w in words_of(text)]
    return {"snake": "_".join(words), "kebab": "-".join(words), "constant": "_".join(words).upper(), "pascal": "".join(w[:1].upper() + w[1:] for w in words), "camel": "".join(w[:1].upper() + w[1:] if i else w for i, w in enumerate(words))}[style]


def _case(text, more, source):
    out = "\n".join(cased(line, more) for line in text.split("\n"))
    return result(out, "Here it is", "Ini hasilnya")


def _counted(text, more, source):
    lines, words = len(text.splitlines()), len(text.split())
    en = {"words": many(words, "word"), "lines": many(lines, "line"), "characters": many(len(text), "character")}
    id_ = {"words": f"{dots(words)} kata", "lines": f"{dots(lines)} baris", "characters": f"{dots(len(text))} karakter"}
    rest = [k for k in en if k != more]
    return both(f"{en[more]}. That is {en[rest[0]]} and {en[rest[1]]}.", f"{id_[more]}. Ada {id_[rest[0]]} dan {id_[rest[1]]}.")


def _sort(text, more, source):
    lines = text.splitlines()
    return both(f"{many(len(lines), 'line is', 'lines are')} sorted, in the clipboard.", f"{dots(len(lines))} baris sudah diurutkan, di papan klip."), "\n".join(sorted(lines, key=lambda line: (line.casefold(), line))), False


def _unique(text, more, source):
    lines = text.splitlines()
    left = list(dict.fromkeys(lines))
    if len(left) == len(lines):
        return both("No line is there twice.", "Tidak ada baris yang ganda.")
    return both(f"{many(len(lines) - len(left), 'line was', 'lines were')} there before, and {many(len(left), 'line is', 'lines are')} left in the clipboard.", f"{dots(len(lines) - len(left))} baris ganda dihapus, sisanya {dots(len(left))} baris di papan klip."), "\n".join(left), False


def _colour(text, more, source):
    numbers = [float(n) for n in re.findall(r"\d+(?:\.\d+)?", text)] if re.match(r"rgb|hsl", text) else []
    if text.startswith("hsl"):
        h, s, l_ = numbers[:3]
        if h > 360 or s > 100 or l_ > 100:
            raise wrong("In HSL the hue goes to 360 and the others to 100 percent.", "Dalam HSL, hue sampai 360 dan yang lain sampai 100 persen.")
        r, g, b = (round(c * 255) for c in colorsys.hls_to_rgb(h / 360, l_ / 100, s / 100))
    elif numbers:
        r, g, b = (int(n) for n in numbers[:3])
        if max(r, g, b) > 255:
            raise wrong("In RGB each number goes from 0 to 255.", "Dalam RGB tiap angka dari 0 sampai 255.")
    else:
        digits = text.lstrip("#")
        digits = "".join(c * 2 for c in digits) if len(digits) == 3 else digits
        r, g, b = (int(digits[i:i + 2], 16) for i in (0, 2, 4))
    h, l_, s = colorsys.rgb_to_hls(r / 255, g / 255, b / 255)
    forms = {"rgb": f"rgb({r}, {g}, {b})", "hex": f"#{r:02x}{g:02x}{b:02x}", "hsl": f"hsl({round(h * 360) % 360}, {round(s * 100)}%, {round(l_ * 100)}%)"}
    if more:
        return both(f"{text} is {forms[more]}. It is in the clipboard.", f"{text} adalah {forms[more]}. Sudah ada di papan klip."), forms[more], False
    en, id_ = _colour_name(h * 360, s, l_)
    return both(f"{forms['hex']} is {en}: {forms['rgb']}, {forms['hsl']}.", f"{forms['hex']} adalah {id_}: {forms['rgb']}, {forms['hsl']}.")


def _colour_name(h, s, l_):
    if l_ < 0.06:
        return "black", "hitam"
    if l_ > 0.96:
        return "white", "putih"
    if s < 0.1:
        name = ("grey", "abu-abu")
    else:
        name = next(n for end, n in ((15, ("red", "merah")), (45, ("orange", "oranye")), (70, ("yellow", "kuning")), (165, ("green", "hijau")), (200, ("cyan", "sian")), (255, ("blue", "biru")), (290, ("purple", "ungu")), (335, ("pink", "merah muda")), (361, ("red", "merah"))) if h < end)
    return ("a dark " + name[0], name[1] + " tua") if l_ < 0.3 else ("a light " + name[0], name[1] + " muda") if l_ > 0.75 else ("a " + name[0] if name[0] != "orange" else "an orange", name[1])


def _chmod(text, more, source):
    if re.fullmatch(r"[0-7]{3,4}", text):
        mode = int(text, 8)
    else:
        nine = text[-9:]
        mode = sum(1 << (8 - i) for i, c in enumerate(nine) if c in "rwxst")
        mode |= (0o4000 if nine[2] in "sS" else 0) | (0o2000 if nine[5] in "sS" else 0) | (0o1000 if nine[8] in "tT" else 0)
    letters = "".join(c if mode >> (8 - i) & 1 else "-" for i, c in enumerate("rwxrwxrwx"))
    for bit, at, sign in ((0o4000, 2, "s"), (0o2000, 5, "s"), (0o1000, 8, "t")):
        if mode & bit:
            letters = letters[:at] + (sign if letters[at] == "x" else sign.upper()) + letters[at + 1:]

    def who(three, names):
        does = [name for bit, name in zip((4, 2, 1), names) if three >> 0 & bit]
        return does
    groups = {}
    for place, (en, id_) in enumerate((("the owner", "pemilik"), ("the group", "grup"), ("others", "yang lain"))):
        groups.setdefault(mode >> (6 - 3 * place) & 7, []).append((en, id_))
    say = lambda i, names, nothing: "; ".join(f"{listed([p[i] for p in people])[i]} {'can ' if not i and can else 'bisa ' if can else ''}{listed(who(can, names))[i] if can else nothing}" for can, people in groups.items())
    special = [t for bit, t in ((0o4000, ("it runs as its owner", "berjalan sebagai pemiliknya")), (0o2000, ("it runs as its group", "berjalan sebagai grupnya")), (0o1000, ("only owners can delete what is inside", "hanya pemilik yang bisa menghapus isinya"))) if mode & bit]
    extra = lambda i: "; " + listed([t[i] for t in special])[i] if special else ""
    return both(f"{mode:03o} is {letters}: {say(0, ('read', 'write', 'run'), 'can do nothing')}{extra(0)}.", f"{mode:03o} adalah {letters}: {say(1, ('membaca', 'menulis', 'menjalankan'), 'tidak bisa apa-apa')}{extra(1)}.")


def _http(text, more, source):
    status = http.HTTPStatus(int(text))
    what = status.description.rstrip(".")
    kata = {200: "berhasil", 201: "berhasil dibuat", 202: "diterima, masih diproses", 204: "berhasil, tanpa isi", 301: "pindah selamanya ke alamat lain", 302: "sementara ada di alamat lain", 304: "tidak berubah sejak terakhir diambil", 307: "sementara ada di alamat lain", 308: "pindah selamanya ke alamat lain",
            400: "permintaannya salah bentuk", 401: "harus masuk dulu", 403: "dilarang, tidak punya izin", 404: "tidak ditemukan", 405: "metode itu tidak diizinkan di sini", 408: "permintaannya terlalu lama", 409: "bertabrakan dengan keadaan sekarang", 410: "sudah tidak ada selamanya", 413: "isinya terlalu besar",
            415: "jenis isinya tidak didukung", 418: "server ini teko teh", 422: "bentuknya benar, tapi isinya tidak bisa diproses", 429: "terlalu banyak permintaan", 500: "ada kesalahan di dalam server", 501: "belum didukung server", 502: "server di belakangnya memberi jawaban salah", 503: "server sedang tidak bisa melayani", 504: "server di belakangnya tidak menjawab tepat waktu"}.get(status.value)
    kinds = [("a note on the way", "pemberitahuan"), ("it worked", "berhasil"), ("look elsewhere", "pengalihan"), ("the mistake is in the request", "kesalahan di pihak yang meminta"), ("the mistake is in the server", "kesalahan di server")][status.value // 100 - 1]
    return both(f"{status.value} is {status.phrase}: {what[:1].lower() + what[1:] if what else kinds[0]}.", f"{status.value} adalah {status.phrase}: {kata or kinds[1]}.")


def _exit(text, more, source):
    n = int(text)
    known = {0: ("it worked", "berhasil"), 1: ("it failed, in a way that the program itself explains", "gagal, sebabnya dijelaskan program itu sendiri"), 2: ("most programs say with it that they were called in a wrong way", "biasanya berarti program dipanggil dengan cara yang salah"),
             126: ("the program is there but may not be run", "programnya ada tapi tidak boleh dijalankan"), 127: ("the program was not found", "programnya tidak ditemukan")}.get(n)
    if not known and 128 < n < 128 + 65 and n - 128 in {s.value for s in signal.Signals}:
        s = signal.Signals(n - 128)
        more_ = (". Often the memory ran out", ". Sering kali karena memori habis") if s == signal.SIGKILL else ("", "")
        known = f"it was ended by signal {s.value}, {s.name}{more_[0]}", f"dihentikan sinyal {s.value}, {s.name}{more_[1]}"
    known = known or ("it failed. What the number means is up to the program", "gagal. Arti angkanya ditentukan program itu")
    return both(f"Exit code {n}: {known[0]}.", f"Kode keluar {n}: {known[1]}.")


def _errno(text, more, source):
    n = getattr(errno, text)
    return both(f"{text} is error number {n}: {os.strerror(n)}.", f"{text} adalah kesalahan nomor {n}: {os.strerror(n)}.")


def _signal(text, more, source):
    s = signal.Signals(int(text))
    what = {"SIGHUP": ("the terminal is gone, or a service shall read its settings again", "terminalnya ditutup, atau layanan diminta membaca ulang pengaturannya"), "SIGINT": ("stop, as with Control C", "berhenti, seperti Control C"), "SIGKILL": ("end at once. A program cannot refuse it", "berhenti seketika. Program tidak bisa menolaknya"),
            "SIGTERM": ("please end. This is what kill sends", "permintaan berhenti. Ini yang dikirim kill"), "SIGSEGV": ("the program touched memory that is not its own", "program menyentuh memori yang bukan miliknya"), "SIGABRT": ("the program gave up by itself", "program menyerah sendiri"), "SIGSTOP": ("pause. SIGCONT goes on", "jeda. SIGCONT melanjutkan"),
            "SIGPIPE": ("nobody reads what it writes any more", "tidak ada lagi yang membaca keluarannya")}.get(s.name, (signal.strsignal(s.value) or "", signal.strsignal(s.value) or ""))
    return both(f"Signal {s.value} is {s.name}: {what[0]}.", f"Sinyal {s.value} adalah {s.name}: {what[1]}.")


def _port_of(text, more, source):
    return both(f"{text} uses port {PORTS[text]}, unless it is told otherwise.", f"{text} memakai port {PORTS[text]}, kecuali diatur lain.")


def _port_for(text, more, source):
    en, id_ = listed([name for name, port in PORTS.items() if port == int(text) and name not in ("postgres", "mongo", "nextjs", "amqp")], 5)
    return both(f"Port {text} is the usual one of {en}.", f"Port {text} biasanya dipakai {id_}.")


def _character(text, more, source):
    code = int(text, 16)
    c = chr(code)
    name = unicodedata.name(c, "") or {10: "LINE FEED", 13: "CARRIAGE RETURN", 9: "TAB", 27: "ESCAPE", 0: "NULL", 8: "BACKSPACE", 127: "DELETE"}.get(code, "")
    shown = f"“{c}” is " if c.isprintable() and not c.isspace() else "That is "
    return both(f"{shown}U+{code:04X}, {code} in decimal" + (f": {name}." if name else "."), f"{shown.replace(' is ', ' adalah ').replace('That adalah', 'Itu')}U+{code:04X}, {code} dalam desimal" + (f": {name}." if name else "."))


def _jwt(text, more, source):
    m = re.search(r"([\w-]+)\.([\w-]+)\.([\w-]*)", text)
    try:
        head, body = (json.loads(base64.urlsafe_b64decode(m[i] + "=" * (-len(m[i]) % 4))) for i in (1, 2))
        if not isinstance(head, dict) or not isinstance(body, dict):
            raise ValueError
    except (TypeError, ValueError):
        raise wrong("That is not a JWT.", "Itu bukan JWT.") from None
    en, id_ = listed([plain(str(k), 30) for k in body], 6)
    ends = body.get("exp")
    when = ("", "")
    if isinstance(ends, (int, float)) and 0 < ends < 1e11:
        date, over = _date(datetime.fromtimestamp(ends)), ends < time.time()
        at = f"{datetime.fromtimestamp(ends):%H:%M}"
        when = f" It {'expired' if over else 'expires'} on {date[0]} at {at}.", f" {'Sudah kedaluwarsa' if over else 'Kedaluwarsa'} pada {date[1]} pukul {at}."
    return both(f"The token uses {plain(str(head.get('alg', 'no algorithm')), 20)} and says: {en}.{when[0]} Its content is in the clipboard. I did not check the signature, so it may be forged.",
                f"Token ini memakai {plain(str(head.get('alg', 'tanpa algoritma')), 20)} dan berisi: {id_}.{when[1]} Isinya ada di papan klip. Tanda tangannya tidak saya periksa, jadi bisa saja palsu."), json.dumps(body, ensure_ascii=False, indent=2), True


def version_key(text):
    """As semver.org orders versions: 1.0.0-beta.2 < 1.0.0-beta.11 < 1.0.0, and what follows a + does not count."""
    text = text.lower().removeprefix("v").split("+")[0]
    numbers, _, before = text.partition("-")
    numbers = [int(n) for n in numbers.split(".")]
    return numbers + [0] * (4 - len(numbers)), not before, [(0, int(p), "") if p.isdigit() else (1, 0, p) for p in before.split(".")] if before else []


def _versions(text, more, source):
    a, b = version_key(text), version_key(more)
    if a == b:
        return both(f"{text} and {more} count as the same version.", f"{text} dan {more} dianggap versi yang sama.")
    new, old = (text, more) if a > b else (more, text)
    return both(f"{new} is newer than {old}.", f"{new} lebih baru daripada {old}.")


def _how(text, more, source):
    _, command, en, id_ = HOW[int(text)]
    return both(f"{command} {en}.", f"{command} {id_}.")


# ---- Cron

def _field(text, low, high, names=()):
    """(the values, the step when it is "*/5", whether it is "*") of one field of a cron line."""
    for i, name in enumerate(names):
        text = re.sub(rf"\b{name}\b", str(i + low if low else i), text)
    values, step = set(), 0
    for part in text.split(","):
        m = re.fullmatch(r"(?:(\*)|(\d+)(?:-(\d+))?)(?:/(\d+))?", part)
        if not m or m[4] == "0" or m[4] and m[2] and not m[3]:      # "5/10" means different things in different crons
            raise ValueError(part)
        start, end = (low, high) if m[1] else (int(m[2]), int(m[3] or m[2]))
        if not low <= start <= end <= high:
            raise ValueError(part)
        values |= set(range(start, end + 1, int(m[4] or 1)))
        step = int(m[4] or 1) if m[1] and "," not in text else 0
    return sorted(values), step, text == "*"


def _run(values, name):
    """Names of values, "Monday to Friday" where three or more follow each other."""
    parts, i = [[], []], 0
    while i < len(values):
        j = i
        while j + 1 < len(values) and values[j + 1] == values[j] + 1:
            j += 1
        for k, word in enumerate((" to ", " sampai ")):
            parts[k] += [name(values[i])[k] + word + name(values[j])[k]] if j - i > 1 else [name(v)[k] for v in values[i:j + 1]]
        i = j + 1
    return listed(parts[0], 31)[0], listed(parts[1], 31)[1]


def cron(line):
    """(English, Indonesian) of when a cron line runs, or ValueError."""
    short_ = {"@hourly": "0 * * * *", "@daily": "0 0 * * *", "@midnight": "0 0 * * *", "@weekly": "0 0 * * 0", "@monthly": "0 0 1 * *", "@yearly": "0 0 1 1 *", "@annually": "0 0 1 1 *"}
    if line == "@reboot":
        return "once, when the computer starts", "sekali, saat komputer menyala"
    parts = short_.get(line, line).split()
    months, weekdays = "jan feb mar apr may jun jul aug sep oct nov dec".split(), "sun mon tue wed thu fri sat".split()
    (minutes, m_step, m_all), (hours, h_step, h_all), (dates, _, d_all), (month, _, mo_all), (days, _, w_all) = (
        _field(text, *limits) for text, limits in zip(parts, ((0, 59), (0, 23), (1, 31), (1, 12, months), (0, 7, weekdays)), strict=True))
    days = sorted({(d - 1) % 7 for d in days})       # Monday first; 0 and 7 are both Sunday
    plain_number = lambda n: (str(n), str(n))
    fixed = not h_step and not h_all and len(minutes) * len(hours) <= 6
    if fixed:
        clock = [f"{h:02}:{m:02}" for h in hours for m in minutes]
        en, id_ = "at " + listed(clock, 9)[0], "pukul " + listed(clock, 9)[1]
    else:
        if m_all:
            en, id_ = "every minute", "setiap menit"
        elif m_step > 1 and 60 % m_step == 0:
            en, id_ = f"every {m_step} minutes", f"setiap {m_step} menit"
        else:
            a, b = _run(minutes, plain_number)
            en, id_ = ("on the hour", "tepat di awal jam") if minutes == [0] else (f"at minute{'s' if len(minutes) > 1 else ''} {a}", f"pada menit {b}")
        if h_all:
            en, id_ = (en + " of every hour", id_ + " setiap jam") if not m_all and not (m_step > 1 and 60 % m_step == 0) else (en, id_)
            en, id_ = ("every hour, on the hour", "setiap jam, tepat di awal jam") if minutes == [0] else (en, id_)
        elif h_step > 1 and 24 % h_step == 0:
            en, id_ = (f"every {h_step} hours, {en}, counted from midnight", f"setiap {h_step} jam, {id_}, dihitung dari tengah malam") if not m_all and m_step < 2 else (f"{en} in every {h_step}th hour, counted from midnight".replace("2th", "2nd").replace("3th", "3rd"), f"{id_} dalam satu jam, setiap {h_step} jam, dihitung dari tengah malam")
        else:
            a, b = _run(hours, plain_number)
            en, id_ = f"{en}, in the hour{'s' if len(hours) > 1 else ''} {a}", f"{id_}, pada jam {b}"
    weekday, number = _run(days, lambda d: DAYS[d]), _run(dates, plain_number)
    every_day, every_date = len(days) == 7, len(dates) == 31
    if every_day and every_date:
        en, id_ = (en + ", every day", id_ + ", setiap hari") if fixed else (en, id_)
    elif every_date and d_all or every_date and parts[2].startswith("*"):
        en, id_ = f"{en}, on {weekday[0]}", f"{id_}, hari {weekday[1]}"
    elif w_all or every_day and parts[4].startswith("*"):
        en, id_ = f"{en}, on day {number[0]} of the month", f"{id_}, tanggal {number[1]}"
    elif parts[2].startswith("*") or parts[4].startswith("*"):
        en, id_ = f"{en}, on day {number[0]} of the month if it is {weekday[0]}", f"{id_}, tanggal {number[1]} kalau jatuh hari {weekday[1]}"
    else:                                            # cron takes one or the other when both are given: few people expect that
        en, id_ = f"{en}, on day {number[0]} of the month and also on every {weekday[0]}", f"{id_}, tanggal {number[1]} dan juga setiap hari {weekday[1]}"
    if len(month) < 12:
        a, b = _run(month, lambda m: MONTHS[m - 1])
        en, id_ = f"{en}, in {a}", f"{id_}, bulan {b}"
    return en, id_


def _cron(text, more, source):
    try:
        en, id_ = cron(text)
    except ValueError:
        raise wrong("That is not a cron line that I can read. It has five parts: the minute, the hour, the day of the month, the month and the day of the week.", "Itu bukan baris cron yang bisa saya baca. Isinya lima bagian: menit, jam, tanggal, bulan, dan hari.") from None
    return both(f"It runs {en}.", f"Berjalan {id_}.")


CONVERT = {"json": _json, "json minify": lambda *a: _json(*a, minify=True), "json valid": lambda *a: _json(*a, only=True), "encode": _encode, "decode": _decode, "hash": _hash, "case": _case, "count": _counted, "sort": _sort, "unique": _unique, "uuid": _uuid, "password": _password, "secret": _secret,
           "unix now": _unix_now, "unix date": _unix_date, "unix of": _unix_of, "week": _week, "base": _base, "size": _bytes, "colour": _colour, "chmod": _chmod, "cron": _cron, "http": _http, "exit": _exit, "errno": _errno, "signal": _signal, "port of": _port_of, "port for": _port_for, "character": _character,
           "jwt": _jwt, "versions": _versions, "how": _how, "regex": None}        # a pattern is tried in a process of its own
