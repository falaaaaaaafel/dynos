# Progress of your scripts in the Island

A script can show what it does, and how far it is, beside the Island. Nothing has to be installed: it is a call of the Island that
already runs. Whether these are shown is a switch in Constants, Island, "Progress of scripts".

```sh
say() { qs -p /usr/share/dynos/dynoshell ipc call activity "$@"; }

say start  backup "Backing up" 0      # ID, title, 0 to 100
say update backup "" 40               # an empty title keeps the one it has
say update backup "Checking" -        # - : how far is not known
say end    backup "Backup is ready"   # goes away; with a title it is said once as a banner, with "" it is not
say list                              # what is shown now, as JSON
```

`start`, `update` and `end` answer `ok`, or `error: …` and change nothing. When the Island does not run, `qs` ends with an error of its
own: end the line with `|| true` where a script should go on.

| | |
|---|---|
| ID | 1 to 24 of `A-Z a-z 0-9 . _ -`, yours to choose; `start` with an ID that is there goes on with that one |
| Title | one line of plain text, cut off after 60 characters |
| Progress | 0 to 100, or `-` |
| At once | 5; one more answers `error: limit: 5 at once` |
| How long | until `end`, or 10 minutes after the last `start` or `update`: a script that stopped leaves nothing behind |

The Island shows the newest one; the others stand in the same place when it ends. A long step that says nothing for 10 minutes should
send an `update` in between. Nothing is written to disk, and after a restart of the Island the list is empty.

A command with a loop:

```sh
total=$(ls *.flac | wc -l); n=0
say start music "Converting music" 0
for f in *.flac; do
    flac -sdc "$f" | opusenc --quiet - "${f%.flac}.opus"
    n=$((n + 1)); say update music "" $((100 * n / total))
done
say end music "$total songs are ready"
```

The limits (how many, how long, short words) follow an idea of Tepi (MIT, (c) 2026 R. Revaldo Vabiansyah).
