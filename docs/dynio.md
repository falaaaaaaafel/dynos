# Dynio

Dynio is the voice assistant of dynOS. Hold or tap **Fn + Command** and talk, in any language; Dynio answers aloud in
British English. Everything runs on this computer: there is no account, no key and no fee.

| Step | What does it | Where |
|---|---|---|
| Hears that somebody speaks | Silero VAD | `ears.cpp` |
| Writes down what was said, in about 100 languages | Whisper small, with whisper.cpp | `ears.cpp` |
| Simple wishes ("volume 40", "buka terminal"), several in one sentence too | patterns, no model | `dynio/commands.py` |
| Questions about this computer, the day, the prayers, the weather; "and tomorrow?" | words that belong together, no model | `dynio/asks.py`, `dynio/times.py` |
| Where it is, the Hijri calendar, prayer times | the same tables and settings as the island | `dynio/here.py` |
| The language of a question, and its own sentences in Indonesian | | `dynio/tongue.py` |
| Everything else | an open language model, with llama.cpp | `dynio/brain.py` |
| Acts, and asks first where it must | the tools | `dynio/tools.py` |
| Sums, units, money, dates, weather, facts | code and free sources, never the model's guess | `dynio/facts.py` |
| Speaks | Kokoro-82M, with ONNX Runtime | `dynio/speech.py`, `dynio/mouth.py` |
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

The names are made up, in honour of people of physics. No voice belongs to a person: each is a mix of two or three of
Kokoro's style vectors, at least 60 % of it British, and Kokoro learned from public-domain, openly licensed and
synthetic speech. `dynio/voices.py` is the whole recipe.

## In which language it answers

The voices are British, so what is said aloud is English. A question that was **written** is answered in writing in the
language it was asked in. In Indonesian Dynio's own sentences are written in Indonesian and spoken in English; what the
language model writes in Indonesian is not read aloud, because the voice cannot.

## What is done before the language model is asked

Most of what people ask a computer needs no language model, and is then done at once and the same way each time. A
sentence can begin with such a wish and go on with more ("dim the screen and write me a poem"): the first part is done, and
the model gets the rest. When it is asked, it gets what it would have had to ask for: the article of the encyclopedia for
"who wrote ...", the words on the screen for "what does this error mean", the clipboard for "translate what I copied".
It never gets to guess which of your apps there are: a wrong name is answered with the list of them.

A reminder that comes back ("every weekday at eight") is kept by the calendar of the island, where it can be changed.

## What it asks first

The rules are in `dynio/tools.py`, not in the model's instructions, so nothing the model reads or writes can change them.

- **Always refuses:** shell commands that delete for good (`rm`, `find -delete`, `dd`, `mkfs`, ...) or that have invisible
  characters in them. It moves files to the trash instead. This catches mistakes of the model; it is no wall against a
  clever command, which is why every command is shown first.
- **Always asks:** a shell command, restart, shut down, sleep, opening a program file, typing text with a Return in it,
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
  request for the European Central Bank's daily rates, and pages that the user has opened.
- The conversation is forgotten after five idle minutes. Dynio keeps reminders, the settings, and facts after "remember
  that ...". "Forget everything" deletes those facts. A history is kept only after `dynio set history on`.

## Memory and speed

Measured on the Mac this system is made for (MacBookPro15,4: four cores, 8 GB), under macOS, with the same engines. The
processor of this Mac slows down to 60 % when it gets warm; that is why there are ranges.

| | Time |
|---|---|
| From the call to "listening" | 0.01 s |
| From the last word to the written text | 1.5 to 3.8 s, of which 0.8 s is waiting for the end |
| From the last word to the first sound: a simple wish | 2.2 to 2.6 s |
| ... a question for the language model | 7 to 13 s |
| ... the first question after a pause | 5 to 8 s more: the model has to be loaded |
| Making speech | 0.5 of its length; when the processor is hot 0.9 to 1.3, and then there are pauses between sentences |

| | Memory while in use | On the disk |
|---|---|---|
| The service, always there | 30 MB | under 1 MB |
| Hearing, only while listening | 320 MB | 191 MB |
| The voice | 530 to 720 MB | 334 MB |
| The language model, large | 1.9 to 3.3 GB, all but 0.2 GB of it file cache | 4.09 GB |
| The language model, small | 1.5 GB, all but 0.2 GB of it file cache | 1.28 GB |

Hearing stops as soon as the text is there. The voice and the language model stop after five idle minutes. A language model
is loaded only if enough memory is available (2.8 GB and 1.9 GB); otherwise Dynio says so. File cache means that the
system can take the memory back at any time without writing to swap.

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
- Long chains of steps, long texts, programming and careful legal, medical or money advice are beyond it.
- It takes in the words on the screen, not pictures. Small or fancy letters are misread.
- Whisper small makes mistakes with names, dialects and noise. A name that it writes wrongly is searched for wrongly.
- It speaks English only. Words of other languages get an English pronunciation.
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
| `{"do":"set","voice":"Bohrin"}` | also `"model"`: auto, small or large; `"history"`: true or false; `"place"`: "Jakarta, Indonesia" |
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
| `answer` | `text`: the next piece; at the end the whole text again with `done`: true and `sources`: ["Wikipedia"] |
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
| Whisper small, q5_1 (OpenAI, converted by ggml) | MIT | 190 MB | package `dynio-models` |
| Silero VAD 6.2 | MIT | 0.9 MB | package `dynio-models` |
| Kokoro-82M and 16 of its voices (hexgrad) | Apache-2.0 | 334 MB | package `dynio-models` |
| Nemotron 3.5 Bolt E2B, Q4_K_M (NVIDIA, from Gemma 4 E2B by Google) | OpenMDW-1.1 (Gemma 4: Apache-2.0) | 4.09 GB | downloaded on request |
| Qwen3.5 2B, Q4_K_M (Alibaba, converted by Unsloth) | Apache-2.0 | 1.28 GB | downloaded on request |
| espeak-ng, called as a separate program | GPL-3.0 | | Arch package |

All of them may be passed on, also in an ISO, with their licence texts (`NOTICE`). Kokoro is stored in single precision:
its half-precision file is smaller (163 MB) but turned some sentences into silence, and the 8-bit files were too slow.

Weather: Open-Meteo.com (CC BY 4.0; free for non-commercial use, under 10,000 requests a day). Facts: Wikipedia (CC BY-SA
4.0). Exchange rates: European Central Bank, for information only. The event `answer` names
them in `sources`; show them with the answer, the licences ask for it.

## Tests

`python3 -m unittest discover -s tests` with `PYTHONPATH=.` in `packages/dynio` needs nothing but Python 3.9 and tests the
patterns, the rules above, the socket, the sums and the formulas with stand-ins for the engines. `tests/engines.py` uses
the real ones: each voice says a sentence, and Whisper has to understand it. The package runs both when it is built.
