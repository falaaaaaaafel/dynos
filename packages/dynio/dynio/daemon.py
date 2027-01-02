"""The Dynio service: one socket, one turn at a time. It starts when somebody calls (dynio.socket) and goes when nobody needs it.

A turn is a task that listens, thinks and speaks. Everything that interrupts it (a new call, stop, the
end of the service) cancels that task, and each step cleans up after itself.
"""
import asyncio
import json
import os
import re
import signal
import socket
import sys
import time
import traceback
from datetime import datetime

from . import VERSION, asks, audio, brain, commands, facts, hand, lessons, skills, socket_path, speech, state, tongue, tools, voices

MODELS = "/usr/share/dynio"
NAMES = "Dynio, dynOS, Wi-Fi, Bluetooth"       # spelling hints for the speech model; the names of the apps come with them
IDLE = 300                           # seconds until the voice, the language model and the conversation are dropped, and then the service itself
SPARE = 60                           # seconds until a language model that was made ready and not asked is dropped
NOTHING, PAUSE, SPOKEN = 7.0, 0.7, 0.22      # seconds: give up, end of a sentence, least speech that counts
GUESS = 0.25                         # seconds of silence after which it is written down as if that had been all
# Nothing is missing behind one of these: the sentence is over as soon as it is understood.
COMPLETE = {"open_app", "close_app", "setting", "control", "now", "islamic", "weather", "time_in", "dates", "reminders", "talk", "nothing", "voice"}
TAP = 0.3                            # seconds: a key that was down for less was tapped, not held
FRAME = audio.FRAME / audio.HEAR
HELLO = {v.name: f"Hello, my name is {v.name}. How can I help you today?" for v in voices.VOICES}


class Speaker:
    """Says an answer while the rest of it is still being written."""

    def __init__(self, daemon):
        self.daemon, self.sentences, self.queue, self.new = daemon, speech.Sentences(daemon.aloud), asyncio.Queue(), True
        self.task = asyncio.ensure_future(self._run())

    def add(self, text, whole=False):
        self.new = False
        self._send(self.sentences.add(text, whole))

    def _send(self, ready):
        for sentence in ready:
            self.queue.put_nowait(self.daemon.mouth.say(sentence, self.daemon.settings["voice"], speech.spoken(sentence, self.daemon.aloud)))

    async def finish(self):
        """Waits until all of it has been said."""
        self._send(self.sentences.end())
        self.queue.put_nowait(None)
        await self.task

    async def _run(self):
        while True:
            sound = await self.queue.get()
            if sound is None:
                return
            pcm = await sound
            if pcm:
                self.daemon.show("speaking")
                await self.daemon.play(pcm, lambda level: self.daemon.tell("level", source="voice", level=round(level, 3)))


class Question:
    """What was asked, and how it went."""

    def __init__(self, said):
        self.said, self.at = said, 0.0
        self.clear = self.failed = self.corrects = False     # understood without the model; an error; "no, I mean ..."
        self.lesson = None                   # the sentence that it was learned as


class Daemon:
    """`play`, `listen` and the engines can be replaced, which is how the tests run without sound."""

    def __init__(self, models=MODELS, ears=None, mouth=None, server=None, play=audio.play, listen=audio.listen, run=tools.run):
        self.settings = state.Settings()
        self.reminders = state.Reminders(self._reminders_changed)
        self.ears = ears or audio.Ears(models, NAMES)
        self.mouth = mouth or audio.Mouth(models)
        self.server = server or brain.Server()
        self.play, self.microphone, self.run = play, listen, run
        self.tools = tools.Tools(self.confirm, self.reminders, self.settings, self._doing, run)
        self.talk = brain.Conversation(self.server, self.tools)
        self.state, self.clients = "idle", set()
        self.followers, self.used = set(), time.monotonic()      # clients that only look on; when it was last needed
        self.turn = self.download = self.idle = None
        self.thought = 0.0                   # when the language model was asked last
        self.by_voice = False
        self.enough = None                   # set while listening: ends the recording
        self.hold, self.pressed = False, None    # listen until told to stop; when Fn + Command went down
        self.asking, self.asked = {}, 0      # questions that wait for a yes
        self.dictating = False               # what is said goes to the one who asked, as text, and is not answered
        self.alarm, self.warming, self.tongue = asyncio.Event(), None, "en"      # tongue: the language of the last question
        self.before = None                   # the question before this one, which the next may correct
        self.waits = None                    # (skill, request): it was asked what exactly is wanted, and the next sentence says it
        self.chimes = audio.chime(587.33, 880.0), audio.chime(880.0, 587.33)       # D5 and A5, a perfect fifth

    @property
    def aloud(self):
        """The language of the voice: it knows two."""
        return "id" if self.tongue == "id" else "en"

    # ---- Messages

    def tell(self, event, **data):
        line = json.dumps({"event": event, **data}, ensure_ascii=False).encode() + b"\n"
        for client in list(self.clients):
            if client.transport.get_write_buffer_size() > 1 << 20:      # a client that stopped reading
                client.close()
                self.clients.discard(client)
            else:
                client.write(line)

    def show(self, now):
        if self.dictating:                   # the desktop shows that in a small way, without the conversation
            self.tell("dictation", state=now)
        elif now != self.state:
            self.state = now
            self.tell("state", state=now)

    async def client(self, reader, writer):
        self.clients.add(writer)
        try:
            async for line in reader:
                if line.strip():
                    try:
                        await self.message(json.loads(line), writer)
                    except (ValueError, KeyError, TypeError) as e:
                        self._reply(writer, "error", text=str(e) if type(e) is ValueError else "I did not understand that message.")
        except (OSError, ValueError):         # gone, or a line that is far too long
            pass
        finally:
            self.clients.discard(writer)
            self.followers.discard(writer)
            self.used = time.monotonic()
            writer.close()

    @staticmethod
    def _reply(writer, event, **data):
        writer.write(json.dumps({"event": event, **data}, ensure_ascii=False).encode() + b"\n")

    async def message(self, m, writer):
        do, self.used = m["do"], time.monotonic()
        if do == "listen":
            self.listen(bool(m.get("hold")))
        elif do == "key":
            self.key(m["phase"])
        elif do == "dictate":
            self.key(m["phase"], True)
        elif do == "rewrite":
            how, text = m["how"], str(m["text"]).strip()
            if how not in brain.REWRITES:
                raise ValueError(f"I cannot do {how} with a text.")
            if not text or len(text) > brain.LONGEST:
                raise ValueError("There is no text." if not text else "That text is too long for me.")
            self.begin(self.rewrite(how, text))
        elif do == "warm":                       # somebody begins to write a question
            self.warm()
        elif do == "stop":
            if self.enough:
                self.enough.set()
            else:
                self.cancel()
        elif do == "cancel":
            self.cancel()
        elif do == "ask":
            text = str(m["text"]).strip()[:4000]
            if text:
                self.begin(self.answer(text, "", bool(m.get("speak", True))))
        elif do == "skill":                      # from a terminal: what it works with comes along, or is what was selected or copied
            skill = skills.find(str(m["name"]), skills.every())
            if not skill:
                raise ValueError(f"There is no skill called {m['name']}.")
            self.begin(self.answer(str(m.get("text", "")).strip()[:4000], "", bool(m.get("speak", False)), skill=skill, given=str(m.get("data", "")), copy=m.get("copy") is True))
        elif do == "skills":
            self._reply(writer, "skills", skills=[{"name": s.name, "about": s.about[:300], "gives": s.gives, "input": s.input, "own": s.own, "cut": s.cut} for s in skills.every().values()])
        elif do == "confirm":
            waiting = self.asking.get(m["id"])
            if waiting and not waiting.done():
                waiting.set_result(m["yes"] is True)
        elif do == "voices":
            self._reply(writer, "voices", voice=self.settings["voice"], voices=[{"name": v.name, "gender": v.gender, "about": v.about} for v in voices.VOICES])
        elif do == "set":
            for name, value in m.items():
                if name != "do":
                    self.settings.set(name, value)
            self.tell("settings", **self.settings.values)
        elif do == "preview":
            voice = voices.find(m["voice"])
            if not voice:
                raise ValueError(f"There is no voice called {m['voice']}.")
            self.begin(self.say(HELLO[voice.name], voice.name))
        elif do == "say":
            self.begin(self.say(str(m["text"])[:4000]))
        elif do == "state":
            if m.get("follow") is True:
                self.followers.add(writer)
            self._reply(writer, "state", state=self.state, version=VERSION, **{k: v for k, v in self.settings.values.items()})
        elif do == "models":
            self._reply(writer, "models", models=[{"name": n, "about": k.about, "bytes": k.bytes, "licence": k.licence, "from": k.url.split("/resolve/")[0],
                                                   "needs_mb": k.needs, "here": bool(brain.path_of(n))} for n, k in brain.MODELS.items()])
        elif do == "download":
            if m.get("stop"):
                if self.download:
                    self.download.cancel()
            elif m["model"] not in brain.MODELS:
                raise ValueError(f"There is no model called {m['model']}.")
            elif self.asking:
                raise ValueError("One question at a time: please answer the one on the screen first.")
            elif not self.download:
                self.download = asyncio.ensure_future(self._guard(self.get_model(m["model"])))
                self.download.add_done_callback(lambda _: setattr(self, "download", None))
        else:
            raise ValueError(f"I do not know the message {do}.")

    # ---- Turns

    def begin(self, work):
        old, self.turn = self.turn, None
        if old:
            old.cancel()
        self.turn = asyncio.ensure_future(self._turn(old, work))
        self.turn.add_done_callback(lambda task: self._over(task, work))

    def cancel(self):
        if self.turn:
            self.turn.cancel()

    def key(self, phase, dictate=False):
        """Fn + Command, as the compositor reports it, or the keys for dictation. Held: listen while it is down. Tapped: listen until it is quiet, or until the next tap."""
        now = time.monotonic()
        if phase == "down":
            self.pressed = None if self.enough else now
            if self.enough:
                self.enough.set()
            elif dictate:
                self.hold = True
                self.begin(self.dictate())
            else:
                self.listen(True)
        elif phase == "up" and self.pressed:
            self.hold = False
            if self.enough and now - self.pressed >= TAP:
                self.enough.set()
            self.pressed = None
        elif phase == "cancel" and self.pressed:     # it became another shortcut
            self.pressed = None
            self.cancel()

    def listen(self, hold):
        self.hold = hold
        if self.asking and self.turn and not self.enough:
            self.by_voice = True                 # called while a question waits: hear the yes or no
            self.alarm_answer.set()
        else:
            self.begin(self.hear_and_answer())
            self.show("listening")               # at once: the engines may still be starting

    async def _turn(self, before, work):
        if before:
            await asyncio.wait([before])
        if self.idle:
            self.idle.cancel()
        await self._guard(work)

    def _over(self, task, work):
        work.close()                             # for a turn that was cancelled before it began
        if self.turn is task:
            self.turn, self.used = None, time.monotonic()
            self.show("idle")
            self.idle = asyncio.get_running_loop().call_later(IDLE, lambda: asyncio.ensure_future(self.rest()))
            self.alarm.set()                     # a reminder may have waited for the end

    async def _guard(self, work):
        try:
            await work
        except (OSError, ValueError) as e:
            self.tell("error", text=str(e))
        except Exception as e:                   # the place, not the words: those may be private
            print(type(e).__name__, *traceback.format_tb(e.__traceback__), file=sys.stderr)
            self.tell("error", text="Something went wrong. Please try again.")

    def warm(self):
        """Loads the language model while the question is still being asked. Whether it is needed is not known yet: if not, it goes soon."""
        if self.warming and not self.warming.done() or getattr(self.server, "ready", False):
            return
        self.warming = asyncio.ensure_future(self._warm())

    async def learn(self):
        """A pattern is made ready when it is first used, and all of them take a tenth of a second: better while the user still speaks.
        Not at once, because the microphone comes first."""
        await asyncio.sleep(0.5)
        await asyncio.get_running_loop().run_in_executor(None, lambda: (commands.plan("a sentence that fits nothing"), skills.every()))

    async def _warm(self):
        try:
            await self.server.start(*self.model())
        except (OSError, brain.NoModel):
            return                               # the question itself will tell, if it needs the model at all
        began = time.monotonic()
        await asyncio.sleep(SPARE)
        while self.turn:
            await asyncio.sleep(1)
        if self.thought < began:
            await self.server.stop()

    def model(self):
        """(name, file) of the language model to ask. One that runs already has its memory: then nothing is asked of the system."""
        wish, now = self.settings["model"], getattr(self.server, "name", None)
        process = self.server.process
        if process and getattr(process, "returncode", 0) is None and now and wish in ("auto", now) and brain.path_of(now):
            return now, brain.path_of(now)
        name = brain.choose(wish)
        return name, brain.path_of(name)

    async def rest(self):
        """Gives all the memory back."""
        self.talk.clear()
        self.waits = None
        if self.warming:
            self.warming.cancel()
            self.warming = None
        for engine in (self.ears, self.mouth, self.server):
            await engine.stop()

    async def hear_and_answer(self):
        self.by_voice = True
        voice = asyncio.ensure_future(self.mouth.start())        # ready by the time the user has finished
        self.warm()
        chime = asyncio.ensure_future(self.play(self.chimes[0]))
        try:
            text, language = await self.hear()
            await voice
        finally:
            voice.cancel()
            chime.cancel()
            await asyncio.gather(voice, chime, return_exceptions=True)
        if text:
            await self.answer(text, language, True, True)
        else:
            await self.play(self.chimes[1])

    async def dictate(self):
        """What is said, as text for the window in front: the desktop types it. Nothing of it is kept here."""
        self.show("idle")
        self.dictating, trouble = True, ""
        try:
            self.show("listening")
            text, language = await self.hear()
            text = " ".join(text.split())                # on one line: a Return could send or run something
            if text:
                self.tell("dictated", text=text, language=language)
        except OSError as e:
            trouble = str(e)
        finally:
            self.dictating = False
            self.tell("dictation", state="idle", error=trouble)

    async def rewrite(self, how, text):
        """A text, made better by the language model alone: no tools, no conversation. Its memory goes back at once, unless a
        conversation has it already."""
        talking = bool(self.server.process)
        try:
            await self.server.start(*self.model())
            self.thought = time.monotonic()
            self.tell("rewritten", how=how, text=await brain.rewrite(self.server, how, text), error="")
        except brain.NoModel:
            self.tell("rewritten", how=how, text="", error="For that I need my language model. Ask me anything once, and I offer to fetch it.")
        except OSError as e:
            self.tell("rewritten", how=how, text="", error=str(e))
        finally:
            if not talking:
                await self.server.stop()

    async def hear(self):
        """(what was said, its language), or ("", "") when nobody spoke."""
        loop = asyncio.get_running_loop()
        enough, written = asyncio.Event(), loop.create_future()
        self.enough = enough                     # None again when the recording is over, while the engines may still report
        spoken = quiet = fresh = 0.0
        guessed = True                           # nothing was said since the last guess

        def on_speech(chance):
            nonlocal spoken, quiet, fresh, guessed
            quiet = 0.0 if chance > 0.5 else quiet + FRAME
            spoken, fresh = (spoken + FRAME, fresh + FRAME) if chance > 0.5 else (spoken, fresh)
            guessed = guessed and chance <= 0.5
            if fresh >= 0.3 and quiet < 0.2:
                fresh = 0.0
                self.ears.tell("p")
            elif quiet >= GUESS and not guessed and spoken >= SPOKEN:       # it may be all: then the text is there when the pause is over
                fresh, guessed = 0.0, True
                self.ears.tell("s")
            # Held for dictation it ends too when nobody speaks: should the compositor read its settings again just then, it forgets the key.
            if not self.hold and quiet >= PAUSE and spoken >= SPOKEN or quiet >= NOTHING and (self.dictating or not self.hold):
                enough.set()

        def on_text(text, language, final):
            text = text if self.dictating else self.mend(text, language)
            if final and not written.done():
                written.set_result((text, language))
            elif text and not final:
                self.tell("heard", text=text, language=language, final=False)
                if not self.hold and not self.dictating and guessed and quiet >= GUESS and not self.asking and self.complete(text):
                    enough.set()

        def on_fault(text):
            if not written.done():
                written.set_exception(OSError(text))
                enough.set()

        def on_frame(pcm):
            self.tell("level", source="mic", level=round(audio.loudness(pcm), 3))
            self.ears.tell("a", pcm)

        self.ears.on_speech, self.ears.on_text, self.ears.on_fault, self.ears.better = on_speech, on_text, on_fault, self.better
        self.show("listening")
        microphone = asyncio.ensure_future(self._microphone(on_frame, on_fault))
        try:
            self.ears.expect(", ".join([NAMES, *sorted({a.name for a in self.tools.apps()})])[:1500], self.tongue)
            await self.ears.start()
            self.ears.tell("r")
            await asyncio.wait_for(enough.wait(), 60)
        except asyncio.TimeoutError:
            pass
        finally:
            self.enough = None
            microphone.cancel()
            await asyncio.gather(microphone, return_exceptions=True)
            self.tell("level", source="mic", level=0.0)
        try:
            self.show("thinking")
            self.ears.tell("e")
            return await asyncio.wait_for(written, 60)
        except asyncio.TimeoutError:
            raise OSError("I could not make out what you said.") from None
        finally:
            self.ears.on_fault = lambda text: None
            if written.done() and not written.cancelled():
                written.exception()
            await self.ears.stop()               # its memory back; it loads again while the user speaks

    def better(self, first, second):
        """Of a short sentence written down in two languages the one that is a wish, or else the one whose words are of its language."""
        for said in (first, second):
            if commands.plan(said[0], self.tools.is_app, last=self.tools.last)[0] or self.tools.lessons.way(said[0]):
                return said
        fits = lambda said: tongue.language(said[0], "") == said[1]
        return second if fits(second) and not fits(first) else first

    def mend(self, text, language):
        """A short sentence that is no wish, but would be one if a word that is none were the one it sounds like: "Nyalakan mod gelap"."""
        wish = lambda said: commands.plan(said, self.tools.is_app, last=self.tools.last)
        if not 1 < len(text.split()) < 9 or wish(text)[0] or self.tools.lessons.way(text):
            return text
        return next((other for other in tongue.near(text, language) if wish(other)[0] and not wish(other)[1]), text)

    def complete(self, text):
        """Whether this is a wish that is understood, and to which nothing can be added."""
        steps, rest = commands.plan(text, self.tools.is_app, last=self.tools.last)
        return bool(steps) and not rest and all(tool in COMPLETE for tool, _ in steps)

    async def _microphone(self, on_frame, on_fault):
        early, started = [], False

        def frame(pcm):                          # the first words may come before the process is up
            nonlocal started
            if started or self.ears.process and self.ears.process.returncode is None:
                if not started:
                    started = True
                    for old in early:
                        on_frame(old)
                on_frame(pcm)
            else:
                early.append(pcm)
        try:
            await self.microphone(frame)
        except OSError as e:
            on_fault(str(e))

    def own(self, text):
        """A sentence of Dynio's own, in the language of the question if it is known in it."""
        return tongue.indonesian(text) if self.tongue == "id" else text

    async def answer(self, said, language, speak, by_voice=False, skill=None, given=None, copy=True):
        """skill: the one that was called by its name. given: what it is to work with, "" when it has to be looked for; only a terminal
        gives something. copy: whether the result goes into the clipboard."""
        self.by_voice = by_voice
        self.tell("heard", text=said or skill.name, language=language, final=True)
        self.show("thinking")
        last, self.tools.last = self.tools.last, None        # what is done next refers to this, or to nothing
        steps, rest, bare = [], said, not said
        before, self.before, now = self.before, None, Question(said)
        before = before if before and time.monotonic() - before.at < lessons.SOON else None
        learns, called = self.tools.lessons, skill
        if not skill:
            if before and before.lesson and lessons.wrong(said):
                steps, rest = [("lessons", {"action": "forget one", "said": before.lesson})], ""
            else:
                other = lessons.meant(said) if before else ""
                now.corrects = bool(other) and self.clear(other, last)
                said = other if now.corrects else said
                steps, rest, skill, bare = self.plan(said, last)
            now.clear = bool(steps and not rest or skill)
            way = None if steps and steps[0][0] == "lessons" else learns.way(said)
            if way and (way[1]["how"] == "told" or not now.clear):
                now.lesson = way[0]
                steps, rest, skill, bare = self.taught(way[1])
        if steps and steps[0][0] == "nothing":
            return
        if not (steps and steps[0][0] == "claude"):
            self.tools.wish = max(said, rest, key=len)           # rest is longer when it was asked what is wanted: both sentences
        self.tongue = language if language in brain.LANGUAGES and language else tongue.language(said, self.tongue) if not language else ""
        if speak:
            await self.mouth.start()
        self.speaker = Speaker(self) if speak else None
        whole, made = [], {}
        self.tools.sources.clear()
        self.tools.made.clear()

        def on_text(text, known=False):
            """known: a sentence of Dynio's own, which is never in a language that the voice cannot speak."""
            whole.append(text)
            self.tell("answer", text=text, done=False)
            if self.speaker and (known or self.by_voice or self.tongue):
                self.speaker.add(text, known)

        def said_so(text):
            on_text((" " if whole else "") + self.own(text), True)
        done = []
        try:
            guess = learns.guess(said) if not (called or now.clear or now.lesson or steps) else None
            if guess and self.settings["learn"] and self.clear(guess):
                if await self.confirm(self.own(tongue.both(f"Did you mean “{guess[:80]}”?", f"Maksud Anda “{guess[:80]}”?")), ""):
                    learns.learn(said, "guessed", guess)
                    now.lesson = lessons.key(said)
                    steps, rest, skill, bare = self.taught({"means": guess})
                else:
                    learns.unlearn(said)
            try:
                for tool, arguments in steps:
                    result = await self.tools.call(tool, arguments)
                    done.append((tool, arguments, result))
                    said_so(result)
                if done and rest:
                    self.talk.note(said[:len(said) - len(rest)].strip(" ,"), "".join(whole).strip())
                    on_text(" ", True)
                if skill:
                    made = await self.use(skill, rest, bare, given, copy, on_text, said_so)
                    if "result" in made and skill.gives != "speech":
                        note = self.own(made["note"])
                        whole.append(f"\n\n{note}\n\n{made['result']}")
                        if self.speaker:
                            self.speaker.add(note, True)
                elif rest:
                    await self.think(rest, on_text)
            except tools.No:
                said_so("All right, I have left it.")
            except (OSError, ValueError) as e:
                now.failed = True
                self.tell("error", text=self.own(str(e)))
                if self.speaker:
                    self.speaker.add(self.own(str(e)), True)
            if not called:
                self.learns(before, now, said, steps if not rest else [], said_so)
            text = "".join(whole).strip()
            self.tell("answer", text=text, done=True, sources=sorted(self.tools.sources), **made)
            if (done and not rest or skill and given is None) and text:       # what a terminal asked for is no part of the conversation
                self.talk.note(said, text[:1500])
            self.settings.log(said or skill.name, text)
            if self.speaker:
                await self.speaker.finish()
        finally:
            if self.speaker:
                self.speaker.task.cancel()
                self.mouth.hush()
                await asyncio.gather(self.speaker.task, return_exceptions=True)
                self.speaker = None

    def clear(self, said, last=None):
        """Whether all of this can be done at once."""
        steps, rest = commands.plan(said, self.tools.is_app, last=last)
        return bool(steps) and not rest and steps[0][0] not in ("nothing", "lessons")

    def taught(self, way):
        """What a sentence that was learned means, as plan() says it."""
        return ([tuple(way["call"])], "", None, False) if "call" in way else self.plan(way["means"], None)

    def learns(self, before, now, said, steps, said_so):
        """Looks at a question and the one before it, and learns from them (lessons.py), if the user wants that. Not from what the model
        does once a text of somebody else was read: that may have told it to."""
        know = self.tools.lessons
        self.before, now.at, now.said = now, time.monotonic(), said
        if not self.settings["learn"]:
            return
        if before and now.corrects and not now.failed:
            if before.lesson or before.failed and not before.clear and lessons.teachable(before.said):
                know.learn(before.lesson or before.said, "corrected", said)
                return said_so(tongue.both("Next time I will know what you mean.", "Lain kali saya tahu maksud Anda."))
            know.unlearn(before.said)                # what the model did for it was not right
        if before and steps and now.clear and not now.failed and (before.failed or not before.clear and not before.lesson and not asks.topic(before.said)) and (now.corrects or lessons.alike(before.said, said)):
            know.suppose(before.said, said)
        elif not self.tools.seen and not now.clear and not now.lesson and not now.failed and len(self.tools.made) == 1:
            know.did(said, *self.tools.made[0])

    def plan(self, said, last):
        """(what can be done at once, what is left, the skill for that, whether nothing was said but what calls it)."""
        found = skills.every()
        waits, self.waits = self.waits, None
        named = skills.named(said, found)
        if named:
            return [], named[1], named[0], not named[1]
        steps, rest = commands.plan(said, self.tools.is_app, last=last)
        chosen = skills.choose(rest, found) if rest else None
        if chosen:
            return steps, rest, chosen.skill, chosen.bare
        if waits and rest and not steps:
            return [], f"{waits[1]}: {rest}", waits[0], False
        return steps, rest, None, False

    async def use(self, skill, said, bare, given, copy, on_text, said_so):
        """Lets the language model work with a skill. What the answer needs besides its text: the result alone, a note about it, and
        whether it is good."""
        material, whole, left = given or "", True, ""
        if not material:
            material, whole = await self.gather(skill, said, bare)
        if bare and not material:
            if given is not None:
                raise ValueError("Tell me in one sentence what you need.")
            self.waits = skill, said or skill.name
            said_so("Tell me in one sentence what you need.")
            return {}
        if material:
            material, left = skills.fit(skill, said, material, whole)
            self.tools.wish = f"{self.tools.wish or skill.name}\n\n{material}"      # "fix this code" alone would tell Claude nothing
        try:
            name, path = self.model()
        except brain.NoModel:
            if given is not None:
                raise ValueError(f"For that I need my language model. Fetch it with: dynio download {brain.advise(self.settings['model'])}") from None
            await self.offer(on_text)
            return {}
        self.tools.seen |= ({tools.PRIVATE} if material and given is None else set()) | ({tools.OUTSIDE} if skill.own else set())
        await self.server.start(name, path)
        self.thought = time.monotonic()
        speech_, streamed = skill.gives == "speech", lambda text: self.tell("answer", text=text, done=False)
        made = await skills.work(self.server, skill, said, material, self.aloud if self.by_voice else self.tongue, self.run, on_text if speech_ else streamed,
                                 lambda text: self.tell("doing", text=text))
        notes = [made.note] if made.note else [] if speech_ else ["Here is the text."]
        if copy and not speech_:
            try:
                await self.copy(made.result)
                notes.append("It is in the clipboard.")
            except OSError:
                notes.append("I could not put it into the clipboard.")
        notes += [left] if left else []
        notes += [f"The skill {skill.name} is too long for me: I used only its beginning."] if skill.cut else []
        notes += ['Claude can do more: say "ask Claude".'] if skill.gives == "code" and not made.good and hand.program() else []
        if speech_ and notes and given is None:
            said_so(" ".join(notes))
        return {"result": made.result, "note": " ".join(notes), "good": made.good, "skill": skill.name}

    async def gather(self, skill, said, bare):
        """(what the request is about, whether that is all of it): what is selected, copied, on the screen or in the file that it names.
        ValueError when it speaks of something that is nowhere: the model would make it up."""
        path = re.search(r"(?<!\S)(?:~|/home)/[^\s\"']+\.\w+", said) if "file" in skill.input else None
        if path:
            self.tools.seen.add(tools.PRIVATE)
            self.tell("doing", text=f"Reading {os.path.basename(path[0])}")
            text = await asyncio.get_running_loop().run_in_executor(None, tools.read_file, path[0])
            return text, os.path.getsize(tools.home(path[0])) <= 12_000          # as much as read_file() takes
        places = skills.sources(skill, said)
        for place in places:
            try:
                text = await self._read(place)
            except (OSError, ValueError):        # nothing is selected, or it is a picture
                continue
            if text.strip() and ("last error" not in skill.input or place == "screen" or skills.FAILED.search(text)):
                return text, True
        if places and skills.must(skill) and (bare or skills.POINTS.search(said)):
            raise ValueError("I found nothing to work with. Select it or copy it first, and ask me again.")
        return "", True

    async def _read(self, place):
        if place in ("selection", "clipboard"):  # by itself and not with the tool, which gives only the beginning
            self.tell("doing", text=f"Reading the {place}")
            return await self.run("wl-paste", *(["--primary"] if place == "selection" else []), "--no-newline", "--type", "text", limit=200_000)
        if place == "last error":
            self.tell("doing", text="Looking for the last error")
            return await self.run("journalctl", "--user", "--boot", "--priority=err", "--lines=15", "--no-pager", "--output=cat")
        return await self.tools.call("read", {"source": place})

    async def copy(self, text):
        """Into the clipboard, without a line end: that could run a command as soon as it is pasted. In a scope of its own, because
        what was copied is gone with the program that holds it, and Dynio goes after five minutes. That program keeps its output open,
        so it must not be the pipe that run() waits for."""
        await self.run("systemd-run", "--user", "--quiet", "--collect", "--scope", "--slice=app.slice", "--", "sh", "-c", "exec wl-copy --type text/plain >/dev/null 2>&1",
                       text=text.rstrip("\n"))

    def _doing(self, tool, text):
        self.tell("doing", text=text)
        speaker = getattr(self, "speaker", None)
        if self.by_voice and speaker and speaker.new and tools.TOOLS[tool].level == tools.LOOKUP:
            speaker.add("Saya lihat dulu. " if self.aloud == "id" else "Let me check. ")        # the answer takes some seconds; this is not a part of it

    async def prepare(self, said, language):
        """(an answer or "", what was found, for the model). What is on the screen or was copied is read when the question is about it. "Who was Marie Curie?" is answered by the article with that name. For any
        other question about the world the model gets what there is, and need not ask for it: that saves it half of its time."""
        source = asks.source(said)
        if source:
            try:
                return "", [("read", {"source": source}, brain.data(await self.tools.call("read", {"source": source})))]
            except ValueError:
                return "", []                    # nothing there: the model finds that out, and says it
        found = asks.topic(said)
        if not found or tools.PRIVATE in self.tools.seen:            # then the words may not go out unasked
            return "", []
        topic, exact = found
        for much in (["yes", ""] if exact else [""]):
            arguments = {"topic": topic, "language": language, **({"exact": much} if much else {})}
            try:
                result = await self.tools.call("look_up", arguments)
            except facts.Offline:
                return "", []
            except ValueError:
                continue
            if much:
                return result, []
            return "", [("look_up", {"topic": topic}, brain.data(result))]
        return "", []

    async def think(self, said, on_text):
        language = self.aloud if self.by_voice else self.tongue      # what the voice can speak
        looking = asyncio.ensure_future(self.prepare(said, language))
        try:
            await self._think(said, on_text, language, looking)
        finally:
            looking.cancel()
            await asyncio.gather(looking, return_exceptions=True)

    async def _think(self, said, on_text, language, looking):
        try:
            name, path = self.model()
        except brain.NoModel:
            answer, _ = await looking
            if answer:
                return on_text(answer)
            return await self.offer(on_text)
        starting = asyncio.ensure_future(self.server.start(name, path))
        starting.add_done_callback(lambda task: task.cancelled() or task.exception())       # with an answer at hand it goes on loading
        answer, known = await looking
        if answer:
            on_text(answer)
            self.talk.note(said, answer)
            return
        await asyncio.shield(starting)
        self.thought = time.monotonic()
        about = f"It is {datetime.now():%H:%M} on {facts.spoken_date(datetime.now())}."
        place = await self.tools.town()
        if place:
            about += f" The user is in {place}."
        if self.settings.notes():
            about += " The user asked you to remember: " + "; ".join(self.settings.notes()) + "."
        await self.talk.ask(said, about, on_text, language, known)

    async def offer(self, on_text):
        """There is no language model yet: asks whether to fetch one."""
        wanted = brain.advise(self.settings["model"])
        if not await self.ask_download(wanted):
            raise tools.No
        if not self.download:
            self.download = asyncio.ensure_future(self._guard(self.get_model(wanted, asked=True)))
            self.download.add_done_callback(lambda _: setattr(self, "download", None))
        on_text("I am fetching it now. I will tell you when it is ready.")

    async def say(self, text, voice=None):
        await self.mouth.start()
        language = tongue.language(text, self.aloud) or "en"
        for part in speech.Sentences(language).add(text + "\n"):
            pcm = await self.mouth.say(part, voice or self.settings["voice"], speech.spoken(part, language))
            self.show("speaking")
            await self.play(pcm, lambda level: self.tell("level", source="voice", level=round(level, 3)))

    # ---- Asking first

    async def confirm(self, title, detail, by_ear=None):
        """True only for a yes. Shows exactly what will happen; hears the answer when the user is talking to Dynio."""
        if getattr(self, "speaker", None):
            await self.speaker.finish()          # what was being said comes first
            self.speaker = Speaker(self)
        self.asked += 1
        number, answer = self.asked, asyncio.get_running_loop().create_future()
        self.asking[number], self.alarm_answer = answer, asyncio.Event()
        self.tell("confirm", id=number, title=title, detail=detail)
        listening = asyncio.ensure_future(self._hear_yes(answer, title, detail, self.by_voice if by_ear is None else by_ear))
        yes = False
        try:
            yes = await asyncio.wait_for(asyncio.shield(answer), 90) is True
        except asyncio.TimeoutError:
            pass
        finally:
            del self.asking[number]
            answer.cancel()
            listening.cancel()
            await asyncio.gather(listening, return_exceptions=True)
            self.tell("confirmed", id=number, yes=yes)
            self.show("thinking")
        return yes

    async def _hear_yes(self, answer, title, detail, by_ear):
        if by_ear:
            read, choose = (" Anda bisa membacanya di layar.", " Ya atau tidak?") if self.aloud == "id" else (" You can read it on the screen.", " Yes or no?")
            await self.say(title + (read if len(detail) > 60 else f" {detail}." if detail else "") + choose)
        else:
            await self.alarm_answer.wait()
        while not answer.done():
            self.alarm_answer.clear()
            self.hold = False
            text, _ = await self.hear()
            clear = commands.yes_or_no(text)
            if clear is not None and not answer.done():
                answer.set_result(clear)
                return
            if text:
                await self.say("Jawab dengan ya atau tidak." if self.aloud == "id" else "Please say yes or no.")
            else:
                await self.alarm_answer.wait()   # until the user calls again or clicks

    # ---- The language model's file

    def ask_download(self, name, by_ear=None):
        model = brain.MODELS[name]
        return self.confirm(f"For that I need my language model. Shall I download it? It is {model.bytes / 1e9:.1f} gigabytes and free.",
                            f"{model.about}, {model.bytes / 1e6:,.0f} MB, from {model.url.split('/resolve/')[0]}, licence {model.licence}", by_ear)

    async def get_model(self, name, asked=False):
        if not asked and not await self.ask_download(name, False):
            return
        loop, last, stop = asyncio.get_running_loop(), 0.0, []

        def progress(done):
            nonlocal last
            if time.monotonic() - last > 1:
                last = time.monotonic()
                loop.call_soon_threadsafe(lambda: self.tell("download", model=name, done=done, total=brain.MODELS[name].bytes))
        try:
            await loop.run_in_executor(None, brain.fetch_model, name, progress, lambda: bool(stop))
        finally:
            stop.append(True)
        self.tell("download", model=name, done=brain.MODELS[name].bytes, total=brain.MODELS[name].bytes)
        if not self.turn:
            self.begin(self._ready(name))

    async def _ready(self, name):
        await self.server.start(name, brain.path_of(name))       # the first start reads the instructions: better now than at the first question
        await self.say("My language model is ready. Ask me anything.")

    # ---- Reminders

    def _reminders_changed(self):
        self.alarm.set()

    async def watch_reminders(self):
        """Looks at the clock, not at a timer: time asleep counts too. Waits without waking up when there is nothing to wait for."""
        while True:
            self.alarm.clear()
            if self.reminders.items and not self.turn:
                for r in self.reminders.due():
                    self.tell("reminder", text=r["text"], at=r["at"])
                    self.begin(self._remind(r["text"]))
                    await asyncio.sleep(0)
            wait = None
            if self.reminders.items:
                wait = min(20.0, max(0.2, (state.moment(self.reminders.items[0]["at"]) - datetime.now()).total_seconds()))
            try:
                await asyncio.wait_for(self.alarm.wait(), wait)
            except asyncio.TimeoutError:
                pass

    async def _remind(self, text):
        try:
            await self.run("notify-send", "--app-name=Dynio", "--icon=appointment-soon", "--urgency=critical", "--", "Dynio", text or "Your time is up.")
        except OSError:
            pass
        for _ in range(3):
            await self.play(self.chimes[0])
        await self.say(f"Your reminder: {text}." if text else "Your time is up.")

    # ---- The service

    async def unneeded(self):
        """Returns when nobody has needed Dynio for a while. Whoever calls after that starts it again within a blink."""
        while True:
            left = self.used + IDLE - time.monotonic()
            if self.turn or self.download or self.asking or self.reminders.items or self.clients - self.followers:
                left = max(left, IDLE / 10)
            if left <= 0:
                return
            await asyncio.sleep(left)

    async def serve(self, path, given=None):
        """`given` is the socket when systemd holds it: then it stays when Dynio goes, and keeps who calls in the meantime."""
        if given:
            server = await asyncio.start_unix_server(self.client, sock=given, limit=1 << 16, cleanup_socket=False)
        else:
            if os.path.exists(path):
                os.remove(path)
            old = os.umask(0o177)                # for the user alone
            try:
                server = await asyncio.start_unix_server(self.client, path, limit=1 << 16)
            finally:
                os.umask(old)
        awake = os.path.splitext(path)[0] + ".awake"     # tells the island that there is somebody to listen to
        with open(awake, "w", encoding="utf-8") as f:
            f.write(f"{os.getpid()}\n")
        end = asyncio.Event()
        tasks = [asyncio.ensure_future(self.watch_reminders()), asyncio.ensure_future(self.learn())]
        if given:
            tasks.append(asyncio.ensure_future(self.unneeded()))
            tasks[-1].add_done_callback(lambda _: end.set())
        for sign in (signal.SIGTERM, signal.SIGINT):
            asyncio.get_running_loop().add_signal_handler(sign, end.set)
        try:
            await end.wait()
        finally:
            for task in tasks:
                task.cancel()
            server.close()
            for left in [awake] if given else [awake, path]:
                if os.path.exists(left):
                    os.remove(left)
            for client in list(self.clients):    # at once: nobody should talk to a service that is going
                client.close()
            self.cancel()
            await self.rest()


def main():
    async def start():                           # asyncio.Event wants a running loop on old Pythons
        given = None
        if os.environ.pop("LISTEN_PID", "") == str(os.getpid()) and os.environ.pop("LISTEN_FDS", "") == "1":
            given = socket.socket(fileno=3)
        await Daemon().serve(socket_path(), given)
    asyncio.run(start())
