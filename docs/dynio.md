# Dynio

Dynio is the voice assistant of dynOS. Hold or tap **Fn + Command** and talk, in any language; Dynio answers aloud in
Indonesian or English. Everything runs on this computer: there is no account, no key and no fee.

| Step | What does it | Where |
|---|---|---|
| Hears that somebody speaks | Silero VAD | `ears.cpp` |
| Writes down Indonesian and English, while they are still being spoken | TinyASR | `ears.cpp` |
| Writes down about 100 other languages, at the end of the sentence | Whisper small, with whisper.cpp | `ears.cpp` |
| Simple wishes ("volume 40", "buka terminal"), several in one sentence too | patterns, no model | `dynio/commands.py` |
| Questions about this computer, the day, the prayers, the weather; "and tomorrow?" | words that belong together, no model | `dynio/asks.py`, `dynio/times.py` |
| Git, code, ports, services, packages, JSON, encodings and the like, for programmers | patterns, no model | `dynio/dev.py` |
| Where it is, the Hijri calendar, prayer times | the same tables and settings as the island | `dynio/here.py` |
| The language of a question, and its own sentences in Indonesian | | `dynio/tongue.py` |
| Work with code and texts ("write a bash script that ...", "explain this error") | a skill: a short text for the model for just that task | `dynio/skills.py`, `skills/` |
| A large coding task, when the user says "ask Claude to ..." | Claude Code, in a terminal, after a yes | `dynio/hand.py` |
| Everything else | an open language model, with llama.cpp | `dynio/brain.py` |
| Acts, and asks first where it must | the tools | `dynio/tools.py` |
| Sums, units, money, dates, weather, facts | code and free sources, never the model's guess | `dynio/facts.py` |
| Speaks Indonesian and English | Supertonic 3, with ONNX Runtime | `dynio/speech.py`, `dynio/mouth.py` |
| Holds it together | the service | `dynio/daemon.py` |

## The voices

| Voice | | Character |
|---|---|---|
| Curielle (first choice) | female | warm and clear |
| Noethra | female | calm and exact |
| Faradine | female | bright and lively |
| Meitna | female | soft and quiet |
| Newtara | female | confident and quick |
| Keplen | male | friendly and even |
| Bohrin | male | deep and unhurried |
| Galvion | male | young and brisk |

The names are made up, in honour of people of physics. Each voice is one of the preset styles that come with Supertonic 3,
with a speed of its own, and speaks both languages. `dynio/voices.py` is the whole list.

## In which language it answers

In the one it was asked in, aloud and in writing, when that is Indonesian or English: Dynio's own sentences are there in both, and the
language model is told which one to write. The voice speaks these two. A question that was **spoken** in another language is
answered in English. One that was **written** in another language is answered in writing in that language; what the language
model writes then is not read aloud.

## What is done before the language model is asked

Most of what people ask a computer needs no language model, and is then done at once and the same way each time. A
sentence can begin with such a wish and go on with more ("dim the screen and write me a poem"): the first part is done, and
the model gets the rest. When it is asked, it gets what it would have had to ask for: the article of the encyclopedia for
"who wrote ...", the words on the screen for "what does this error mean", the clipboard for "translate what I copied".
It never gets to guess which of your apps there are: a wrong name is answered with the list of them.

A reminder that comes back ("every weekday at eight") is kept by the calendar of the island, where it can be changed.

## For programmers

`dynio/dev.py` answers these without a language model and without the internet, in English and Indonesian. An answer is
what git, ripgrep, systemd, pacman or a standard says, never a guess.

| About | For example |
|---|---|
| The project in front | "what kind of project is this", "versi proyek ini berapa", "which dependencies does this project have" |
| Git, reading | "what did I change in this project", "commit terakhir apa", "who changed main.py last", "ada yang belum di-push?" |
| Git, changing (asks) | "commit with the message Fix the parser", "pindah ke branch main", "push my commits" |
| Its commands (asks) | "run the tests", "build proyek ini", "run the linter", "rapikan kode" |
| Its code | "where is parse_all defined", "di mana parseAll dipakai", "list the TODOs", "berapa baris kode proyek ini" |
| The computer | "what is running on port 3000", "aplikasi apa yang paling boros RAM", "is the nginx service running", "is docker installed" |
| What was copied | "format this JSON", "decode the JWT in the clipboard", "urutkan baris di clipboard", "test the regex \d+ on the clipboard" |
| Conversions | "255 in hex", "sha256 of hello", "chmod 755 artinya apa", "cron 0 9 * * 1-5", "what date is 1700000000", "#ff8800 in rgb" |
| Codes and commands | "what does exit code 137 mean", "HTTP 502 artinya apa", "how do I undo the last commit" |

**Which project.** The one whose terminal is in front: Dynio looks for the shell in that window and where it works. If
the window in front is something else, the last project counts. "... in the project NAME" and "use the project NAME" look for a
folder of that name in the home folder.

**What it may do.** Looking changes nothing: git is called so that the settings of a strange repository cannot start a
program. Commands come from a fixed list and get a list of arguments, never a shell; each is shown with its folder and runs
only after a yes. There is no force, reset, clean or delete in that list. Tests and builds may take 15 minutes, git 2.

**Passwords and keys** go into the clipboard, marked as secret, so that the clipboard history does not keep them. They are
not said, not shown and not in the history of Dynio.

## Work for Claude

"Ask Claude to fix the failing tests", "minta Claude perbaiki bug ini": then Dynio opens Claude Code in a terminal, if it is
installed. "Give this to Claude" and "ask Claude" alone mean what was asked before, with the text or code that it was about. When code of a
skill is still broken or not complete, Dynio says that this is possible.

It starts in the folder that was named ("... in the project shop"), else in the project in front, else in the last one. Without any it
gets an empty folder, and sees nothing but the words. What is said there goes over the internet to Anthropic. So only the user's own words
lead there, the language model is not told of it, and each time the question shows the words and the folder.

## Skills

A skill is a short text that tells the language model how to do one kind of work well. There are 47: `dynio skills` lists
them. Most are for programming: write Bash, Python or another language, explain code or an error, correct, review, simplify, test,
commit message, pull request, regex, SQL, Dockerfile, systemd unit, PKGBUILD, Git help and more. Some are for the day: summary,
mail, studying, quiz, tasks from notes, English and Indonesian.

- **How one is chosen.** By its words, in code and not by the model: "write a Python function that ...", "jelaskan kode ini".
  A request has to begin with them, so a sentence that only mentions a script calls nothing. Or by name: "use the review skill",
  `/review`. Only the one chosen text goes to the model, so more skills cost no time.
- **What it works with.** What the request brings along; else what is selected, then what was copied. "Explain this error" also looks
  at the screen and then at the last errors of your session in the system's log. When nothing is there, Dynio says so and makes nothing up.
- **What comes of it.** Code and texts are shown and lie in the clipboard, and one sentence is said about them. An explanation is
  read aloud. Dynio never runs the code. It looks at Python, JSON, TOML and Bash without running them; what is broken goes
  back to the model once, and if it is still broken, Dynio says that.
- **What does not fit.** Of a long log it reads the first error and the end, of a change every file in part, and says what it left
  out. Code that should come back whole is refused when it is too long (about 6,900 characters): half a program must not look like all of it.

In a terminal only the result is on stdout, all else on stderr, and the exit code is 1 when something is wrong:

    git diff --staged | dynio commit          or just: dynio commit
    make 2>&1 | dynio explain
    dynio review parser.py
    dynio fix < old.py > new.py
    dynio code "a function that finds duplicate files"

Into a pipe, the clipboard stays as it is. What a terminal asks is no part of the spoken conversation.

**Your own skill** is a file `~/.local/share/dynio/skills/NAME/SKILL.md`. It works at once, and takes the place of ours with the same name:

    ---
    name: standup
    description: Makes a short report for the morning meeting.
    words: write/make my standup, buatkan laporan pagi
    ---
    Write three lines: what was done, what comes today, what is in the way. No greeting.

| Field | Meaning | Without it |
|---|---|---|
| `words` | what calls it, with commas between. `write/make`: either word. `*`: one to three words of any kind | the name, and what the description has in quotation marks |
| `input` | where its material may come from: selection, clipboard, screen, file, last error; in a terminal also git diff, git branch, git log. `nothing`: it also works without | no material |
| `gives` | `speech` is read aloud; `code` and `text` are shown and copied | text |
| `most` | the longest answer, in pieces of about three letters, up to 1500 | 500 |

The format is the open one that Claude Code and others use, so a SKILL.md from elsewhere works too. Of a long one only the first
4,000 characters are used, and Dynio says so. Programs and further files that it speaks of are not used. Write for a small model: one task, short
orders, one small example.

A skill is only text for the model. Nothing in it is run, the model has no tools while it uses one, and after a skill of yours
or after text that was selected or copied, the rules below ask before they act. A skill cannot change those rules.

The server has room for one conversation. A skill takes the place of the long instructions there, so these are brought back from
their file before the next ordinary question, and only then. Without that, the question would wait until they have been read again.

## What it asks first

The rules are in `dynio/tools.py`, not in the model's instructions, so nothing the model reads or writes can change them.

- **Always refuses:** shell commands that delete for good (`rm`, `find -delete`, `dd`, `mkfs`, ...) or that have invisible
  characters in them. It moves files to the trash instead. This catches mistakes of the model; it is no wall against a
  clever command, which is why every command is shown first.
- **Always asks:** handing something to Claude, a shell command, the commands of a project, a commit, push, pull or change of branch, restart, shut down, sleep, opening a program file, typing text with a Return in it,
  forgetting what it was told to remember, downloading a language model.
- **Asks once text that the user did not write is in the conversation** (from the clipboard, the screen, a file, the
  web): opening or closing apps, opening pages, typing, remembering; and looking things up, if that text was private.
  A page that says "open this address" can therefore not do so behind the user's back.
- **Never:** sending mail, paying or changing passwords. There is no tool for it. `sudo` cannot ask for a password.

The question shows exactly what will run, and that is what runs. Only a clear yes counts, spoken or clicked. No answer
in 90 seconds means no. A program that runs as the same user can also answer through the socket; that is the same limit
as for every other setting of the desktop.

## Privacy

- The microphone is open only between the call and the end of the sentence. There is no wake word.
- Sound, text and screen pictures never leave the computer and are never written to the disk (the screen picture lies in
  memory for the moment it is read).
- These things leave it, and only these: the search words for Wikipedia, the name of a town for Open-Meteo, a plain
  request for the European Central Bank's daily rates, pages that the user has opened, and what the user hands to Claude.
- The conversation is forgotten after five idle minutes. Dynio keeps reminders, the settings, and facts after "remember
  that ...". "Forget everything" deletes those facts and what it has learned. A history is kept only after `dynio set history on`.

## Learning

The language model itself does not change. What grows is a list of sentences and what they mean (`lessons.py`,
`~/.local/share/dynio/lessons.json`, for the user alone to read; 200 at most, the oldest go). It never leaves the computer.

| How | For example |
| --- | --- |
| Told | "Kalau aku bilang kerja, buka Quantum dan nyalakan mode gelap." "When I say cave, turn the brightness down." |
| Corrected, after something failed | "Bukan, maksudku kecerahan 20." "No, I mean ..." |
| Said again in other words within 90 seconds | the next time Dynio asks "Maksud Anda ...?", and knows it after a yes |
| Done twice in the same way by the language model | from then on it is done at once, without the model. Only apps, settings, playing, and facts of this computer |

- "Apa yang sudah kamu pelajari?" lists it. "Lupakan arti kerja", "lupakan pelajaran terakhir" and "lupakan semua pelajaran" take it
  back, and so does "salah" right after something that was learned.
- "Berhenti belajar" (or `dynio set learn off`): then it learns only what it is told. "Mulai belajar lagi" turns it on.
- A lesson is another way to say what Dynio can do already. What asks for a yes still asks. Yes, no and stop keep their meaning.
- From what the language model does nothing is learned once a file, the screen, the clipboard or a page from the web was read in
  the conversation: such a text might tell the model what to do. The user's own words count all the same.

## Memory and speed

Measured on the Mac this system is made for (MacBookPro15,4: four cores, 8 GB): hearing and speaking under
Linux, the rest under macOS with the same engines. The processor of this Mac slows down to 60 % when it gets warm; that is why there are ranges.

| | Time |
|---|---|
| From the call to "listening" | 0.01 s |
| From the last word to the written text | 0.35 to 0.8 s; the first words are there while the user still speaks |
| From the last word to the first sound: a simple wish | 0.8 to 1.3 s |
| ... a question for the language model | 3 s; the voice starts while the answer is still being written |
| ... the first question after a pause | 5 to 8 s more: the model has to be loaded |
| Writing down a sentence of 12 s, Indonesian | 0.36 s |
| Making speech | 0.19 to 0.25 of its length (the voice before this one: 0.53 to 0.69) |

| | Memory while in use | On the disk |
|---|---|---|
| The service, always there | 30 MB | under 1 MB |
| Hearing, only while listening | 160 to 200 MB | 275 MB |
| The voice | 500 MB | 401 MB |
| The language model, large | 1.9 to 3.3 GB, all but 0.2 GB of it file cache | 4.09 GB |
| The language model, small | 1.5 GB, all but 0.2 GB of it file cache | 1.28 GB |

Dynio starts to speak while the language model is still writing. The first three pieces may end inside a sentence, at a comma or before
a word such as "because" or "karena"; while one is heard the next is made. What Dynio says of its own is there at once and is not cut.

Hearing stops as soon as the text is there. The voice and the language model stop after five idle minutes. A language model
is loaded only if enough memory is available (2.8 GB and 1.9 GB); otherwise Dynio says so. File cache means that the
system can take the memory back at any time without writing to swap.

**How well it hears.** Of 40 recorded sentences in Indonesian (FLEURS), TinyASR wrote 4.4 % of the words wrongly on this Mac. Together with
the choice of the language, as Dynio uses it, 5.9 % of the words were wrong in Indonesian and 6.0 % in English (40 sentences each), and
the language was right in 79 of 80. Of 64 short spoken wishes, said by Dynio's own voices, all were understood. None of this was measured
with a person at the microphone. Whisper is loaded only when another language is spoken, so the first such sentence takes longer.

**Which model.** Both answered the same 26 questions in English, Indonesian and French, with pretend tools and the
processor slowed down to about 60 %. These are also the questions with which the instructions were improved, so expect a
little less in real life.

| | Chose the right tool | Time for a whole answer, middle value |
|---|---|---|
| Nemotron 3.5 Bolt E2B (`large`) | 22 of 26 | 5.5 s |
| Qwen3.5 2B (`small`) | 19 of 26 | 10 s |

The large one is better and also faster, so Dynio offers it first; the small one is for computers with little free memory
or disk. Neither is in the ISO. Dynio asks before it downloads one, and shows name, size, address and licence. The file must
have the right SHA-256, or it is thrown away. `ggml-vulkan` lets llama.cpp use the graphics chip. On chips like this one
some people found it faster and some slower, so it is optional and untested here.

## What it cannot do

A model this size is a quick helper, not an expert.

- It knows less than large models, mixes up names and years, and can be wrong with confidence. That is why numbers and
  facts come from tools, with the source named. A fact without a source is from the model's memory: check it if it matters.
- Programming: with a skill it is of use for one small thing at a time: a function, a script of a page, an error message, a commit message.
  It does not know your project, cannot run or test what it writes, and can be wrong in ways that the check for broken code does not see.
  Read it before you use it. Whole programs, changes over several files and hard bugs are beyond it.
- Long chains of steps, long texts and careful legal, medical or money advice are beyond it.
- It takes in the words on the screen, not pictures. Small or fancy letters are misread.
- It mishears names, dialects and noise. A name that it writes wrongly is searched for wrongly.
- It speaks Indonesian and English only. Words of other languages are pronounced as if they belonged to one of these.
- Without internet there is no weather, no exchange rate and no Wikipedia. Dynio says so and does not make an answer up.

## For the desktop: the socket

Socket `$XDG_RUNTIME_DIR/dynio.sock` (`dynio.socket`, only the user can open it). One JSON object per line, both ways. Every
connected program gets every event.

Dynio sleeps until somebody connects: then `dynio.service` starts, in about 0.15 s. It ends by itself when nobody has needed
it for five minutes, no reminder waits and no program is connected. A program that only looks on, as the island, says so with
`{"do":"state","follow":true}`, and is cut off when Dynio goes. While Dynio is awake there is a file `dynio.awake` beside the
socket: whoever wants to hear what Dynio says by itself, a reminder for instance, connects when it appears. With a reminder
to keep, Dynio starts with the desktop (`dynio-reminders.service`).

**To Dynio**

| Message | Meaning |
|---|---|
| `{"do":"key","phase":"down"}` | Fn + Command, see below; also `up` and `cancel` |
| `{"do":"listen"}` | listen until the sentence ends. While Dynio speaks: be quiet and listen. While it asks: hear the yes or no |
| `{"do":"listen","hold":true}` | listen until `stop`, however long the pauses |
| `{"do":"stop"}` | listening: that was all, answer now. Otherwise: stop what you are doing |
| `{"do":"cancel"}` | stop, without an answer |
| `{"do":"ask","text":"...","speak":true}` | a written question; `speak` is true unless given |
| `{"do":"warm"}` | somebody begins to write: load the language model meanwhile. It goes after a minute if nothing is asked |
| `{"do":"confirm","id":3,"yes":true}` | the answer to a `confirm` event |
| `{"do":"voices"}`, `{"do":"preview","voice":"Bohrin"}`, `{"do":"say","text":"..."}` | list, hear, read aloud |
| `{"do":"set","voice":"Bohrin"}` | also `"model"`: auto, small or large; `"history"` and `"learn"`: true or false; `"place"`: "Jakarta, Indonesia" |
| `{"do":"skills"}` | the skills: `name`, `about`, `gives`, `input`, `own`, `cut` |
| `{"do":"skill","name":"review","text":"...","data":"..."}` | use one. `data`: what it works with; without it, what is selected or copied. `copy`: true puts the result into the clipboard; `speak`: false unless given |
| `{"do":"state"}` | what it is doing, and the settings |
| `{"do":"models"}`, `{"do":"download","model":"small"}`, `{"do":"download","stop":true}` | the language models |

Fn + Command: pass on what the compositor says. Its event `dynos>>dynio,down` becomes `{"do":"key","phase":"down"}`, and the
same for `up` and `cancel`. Dynio finds out by itself whether the keys were tapped (it listens until it is quiet, or until
the next tap) or held (it listens until they come up).

**From Dynio**

| Event | Fields |
|---|---|
| `state` | `state`: idle, listening, thinking, speaking. As the answer to a question also `version` and the settings |
| `level` | `source`: mic or voice; `level`: 0 to 1, about 30 times a second. Even steps are even steps in decibels |
| `heard` | `text`, `language` ("id"; empty while unsure), `final` |
| `doing` | `text`: "Checking the weather" |
| `answer` | `text`: the next piece; at the end the whole text again with `done`: true and `sources`: ["Wikipedia"]. After a skill also `skill`, `result` (the code or text alone), `note` (the sentences about it) and `good`: false when it is broken or not complete |
| `confirm` | `id`, `title`, `detail`: show both, in full, with Yes and No |
| `confirmed` | `id`, `yes`: take the question away |
| `reminder` | `text`, `at` |
| `error` | `text`: a plain sentence for the user |
| `voices`, `models`, `settings` | answers to the messages above |
| `download` | `model`, `done`, `total` in bytes |

**Drawing it.** Keep one connection open, send `{"do":"state"}` when it opens, and connect again when it closes. Everything
the island needs comes by itself:

The card need not wait for an answer: with the key it can show "listening" at once, since Dynio may have to wake up first. An
`idle` that comes before the first other state is from before the call.

| When | Show |
|---|---|
| `state` is `listening` | the drop comes out; its size follows `level` with `source` mic |
| `heard` | the words, also while they are still being spoken |
| `state` is `thinking`, `doing` | that it is at work, and at what |
| `state` is `speaking`, `answer` | the text; the drop follows `level` with `source` voice |
| `confirm` | the question with Yes and No, until `confirmed` |
| `error`, `reminder` | the text, for some seconds |
| `state` is `idle` | nothing: back into the menu bar, after a moment to finish reading |

`level` is the loudness in decibels, from 0 (-55 dB, a silent room) to 1 (-12 dB, a raised voice). Take it as the force on the drop, not its size: let a damped spring
follow it, and it will not flicker. The last value of each sound is 0.

In a terminal, `dynio` does the same: `dynio help`.

## Sources and licences

| What | Licence | Size | Where |
|---|---|---|---|
| TinyASR 0.2, the program | Apache-2.0 | 3 MB | part of `dynio-ears`, package `dynio` |
| TinyASR's models for Indonesian and English and for telling languages apart, with its own Silero VAD (MIT) | Apache-2.0 | 84 MB | package `dynio-models` |
| Whisper small, q5_1 (OpenAI, converted by ggml) | MIT | 190 MB | package `dynio-models` |
| Silero VAD 6.2 | MIT | 0.9 MB | package `dynio-models` |
| Supertonic 3 and 8 of its voice styles (Supertone) | OpenRAIL-M | 401 MB | package `dynio-models` |
| Nemotron 3.5 Bolt E2B, Q4_K_M (NVIDIA, from Gemma 4 E2B by Google) | OpenMDW-1.1 (Gemma 4: Apache-2.0) | 4.09 GB | downloaded on request |
| Qwen3.5 2B, Q4_K_M (Alibaba, converted by Unsloth) | Apache-2.0 | 1.28 GB | downloaded on request |

All of them may be passed on, also in an ISO, with their licence texts (`NOTICE`). The licence of Supertonic 3 adds conditions: some
uses are forbidden (its Attachment A: harming or impersonating people, medical advice and others), and whoever passes the model on has to pass
these restrictions on too. The text is in `/usr/share/licenses/dynio-models/LICENSE.supertonic`.

Weather: Open-Meteo.com (CC BY 4.0; free for non-commercial use, under 10,000 requests a day). Facts: Wikipedia (CC BY-SA
4.0). Exchange rates: European Central Bank, for information only. The event `answer` names
them in `sources`; show them with the answer, the licences ask for it.

## Tests

`python3 -m unittest discover -s tests` with `PYTHONPATH=.` in `packages/dynio` needs nothing but Python 3.12 (and git, for the
answers about git) and tests the patterns, the skills, the rules above, the socket, the sums and the formulas with stand-ins for the engines. `tests/engines.py` uses
the real ones: each voice says a sentence, and it has to be understood. The package runs both when it is built.
