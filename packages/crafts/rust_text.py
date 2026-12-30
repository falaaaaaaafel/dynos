"""Finds the string literals of Rust source, so that texts can be changed without touching code, comments or tests."""
import re

TOKEN = re.compile(
    r"""
      (?P<line>//[^\n]*)
    | (?P<block>/\*)
    | (?P<raw>\b(?:b|c)?r(?P<hashes>\#*)")
    | (?P<text>(?:\bb|\bc)?")
    | (?P<char>'(?:\\(?:x[0-9a-fA-F]{2}|u\{[0-9a-fA-F_]+\}|.)|[^\\'\n])')
    | (?P<open>\{)
    | (?P<close>\})
    | (?P<test>\#\[cfg\((?:test|all\(test\b[^\]]*|any\(test\))\)*\])
    | (?P<semicolon>;)
    """,
    re.X,
)
END = re.compile(r'"|\\.', re.S)


def _after_block(source, at):
    """The end of the block comment that starts at `at`; Rust nests them."""
    depth = 0
    for mark in re.finditer(r"/\*|\*/", source[at:]):
        depth += 1 if mark.group() == "/*" else -1
        if depth == 0:
            return at + mark.end()
    return len(source)


def literals(source):
    """Yields (start, end, raw) of the inside of every string literal outside comments and test modules."""
    at, depth, skip, pending = 0, 0, None, False
    while True:
        found = TOKEN.search(source, at)
        if not found:
            return
        kind, at = found.lastgroup, found.end()
        if kind == "hashes":
            kind = "raw"
        if kind == "block":
            at = _after_block(source, found.start())
        elif kind == "test":
            pending = skip is None
        elif kind == "semicolon":
            # `#[cfg(test)] use …;` and `mod tests;` end without a body.
            pending = False
        elif kind == "open":
            depth += 1
            if pending:
                skip, pending = depth, False
        elif kind == "close":
            if skip == depth:
                skip = None
            depth -= 1
        elif kind == "raw":
            end = source.index('"' + found.group("hashes"), at)
            if skip is None and not found.group().startswith("b"):
                yield at, end, True
            at = end + 1 + len(found.group("hashes"))
        elif kind == "text":
            end = at
            for mark in END.finditer(source, at):
                if mark.group() == '"':
                    end = mark.start()
                    break
            if skip is None and not found.group().startswith("b"):
                yield at, end, False
            at = end + 1


def is_test(path):
    """Whether a file only holds tests, by the names the projects give them."""
    parts = path.split("/")
    return any(part in ("tests", "benches", "examples", "fixtures") for part in parts[:-1]) or bool(
        re.search(r"(^|_)tests?(_\w+)?\.rs$|^test_\w+\.rs$|^testing\.rs$|_harness\.rs$", parts[-1])
    )
