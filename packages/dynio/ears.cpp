// dynio-ears WHISPER-MODEL VAD-MODEL [PROMPT]
//
// Hears when somebody speaks and writes down what they said, in the language they said it in. It is a
// process of its own so that its memory is gone when it ends. whisper-cli would do, but it looks at 30
// seconds of sound to find the language of a two-second command; this looks at what was said only.
//
// stdin:  a letter, a 32-bit little-endian length and that many bytes.
//         a: 16 kHz mono 16-bit sound   p: write down what there is so far   e: the end, write it all down   r: forget it
//         s: it is quiet and this may be all: write it down as at the end. When e follows and nothing was said in between, the text is there
// stdout: {"speech":0.98} for every 32 ms, {"text":"...","language":"id","final":true}
#include <whisper.h>
#include <ggml-backend.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

constexpr int RATE = WHISPER_SAMPLE_RATE, FRAME = 512, THREADS = 4;
constexpr int MOST = 60 * RATE;

static std::mutex printing;

static void reply(const std::string & line) {
    std::lock_guard<std::mutex> lock(printing);
    fwrite(line.data(), 1, line.size(), stdout);
    fputc('\n', stdout);
    fflush(stdout);
}

static std::string quoted(const std::string & text) {
    std::string out = "\"";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') { out += '\\'; out += char(c); }
        else if (c < 32) out += ' ';
        else out += char(c);
    }
    return out + '"';
}

// How much of whisper's 30-second window the sound needs. One step of the encoder is two hops of the
// spectrogram, 20 ms. The time to encode grows with this number, so a short command is quick.
static int steps_for(size_t samples) {
    const int needed = int((samples + 2 * WHISPER_HOP_LENGTH - 1) / (2 * WHISPER_HOP_LENGTH));
    return std::min(1500, (needed + 64 + 63) / 64 * 64);
}

class Writer {
public:
    Writer(const char * model, const char * prompt) : prompt(prompt), thread([this, model] { run(model); }) {}

    ~Writer() {
        { std::lock_guard<std::mutex> lock(mutex); quit = hurry = true; }
        wake.notify_one();
        thread.join();
    }

    enum Kind { PARTIAL, GUESS, FINAL };

    // A final request and a guess stop what is still being written. A partial request waits for nobody.
    // until: where the speech ends. A final request that ends where the guess did is the guess.
    void write(std::vector<float> sound, Kind wish, size_t until) {
        std::lock_guard<std::mutex> lock(mutex);
        if (wish == PARTIAL && (busy || waiting)) return;
        if (wish == FINAL && guess.until == until && !anew) {
            if (guess.ready) { answer(guess.text, guess.language, true); guess = {}; language.clear(); return; }
            if (kind == GUESS && !hurry) { kind = FINAL; return; }        // it is being written, or about to be
        }
        guess = {};
        if (wish == GUESS) guess.until = until;
        hurry = busy.load();
        job = std::move(sound);
        waiting = true;
        kind = wish;
        wake.notify_one();
    }

    void forget() {
        std::lock_guard<std::mutex> lock(mutex);
        hurry = busy.load();
        waiting = false;
        anew = true;
        guess = {};
    }

private:
    static void answer(const std::string & text, const std::string & language, bool final) {
        reply("{\"text\":" + quoted(text) + ",\"language\":\"" + language + "\",\"final\":" + (final ? "true}" : "false}"));
    }

    void run(const char * model) {
        whisper_context_params options = whisper_context_default_params();
        options.use_gpu = false;
        whisper_context * ctx = whisper_init_from_file_with_params(model, options);
        reply(ctx ? "{\"ready\":true}" : "{\"error\":\"The speech model could not be loaded.\"}");
        std::unique_lock<std::mutex> lock(mutex);
        while (ctx) {
            wake.wait(lock, [this] { return waiting || quit; });
            if (quit) break;
            std::vector<float> sound = std::move(job);
            const bool whole = kind != PARTIAL;
            if (anew) language.clear();
            waiting = hurry = anew = false;
            busy = true;
            std::string tongue = language;
            lock.unlock();
            const std::string text = sound.empty() ? "" : transcribe(ctx, sound, whole, tongue);
            lock.lock();
            busy = false;
            if (hurry || quit) continue;
            answer(text, tongue, kind == FINAL);         // a guess may have become final meanwhile
            if (kind == FINAL) { guess = {}; language.clear(); }
            else if (kind == GUESS) { guess.text = text; guess.language = tongue; guess.ready = true; }
        }
        whisper_free(ctx);
    }

    // tongue: the language, when it is known from before. It is set to the one that was found.
    std::string transcribe(whisper_context * ctx, const std::vector<float> & sound, bool whole, std::string & tongue) {
        whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
        p.n_threads = THREADS;
        p.audio_ctx = steps_for(sound.size());
        p.print_progress = p.print_realtime = p.print_timestamps = false;
        p.no_timestamps = p.no_context = p.suppress_nst = true;
        p.temperature_inc = 0;                      // one try: a second one doubles the wait
        p.greedy.best_of = 1;
        p.max_tokens = 16 + 12 * int(sound.size() / RATE);      // nobody talks faster; a model that repeats itself is stopped
        p.initial_prompt = prompt;
        p.abort_callback = [](void * self) { return static_cast<Writer *>(self)->hurry.load(); };
        p.abort_callback_user_data = this;
        if (tongue.empty()) {
            // Whisper sets the length of its window only when it starts to write, so let it start and stop at once.
            p.language = "en";
            p.encoder_begin_callback = [](whisper_context *, whisper_state *, void *) { return false; };
            whisper_full(ctx, p, sound.data(), int(sound.size()));
            p.encoder_begin_callback = nullptr;
            std::vector<float> chance(whisper_lang_max_id() + 1);
            const int found = whisper_lang_auto_detect(ctx, 0, THREADS, chance.data());
            if (found < 0) return "";
            p.language = whisper_lang_str(found);
            if (chance[found] > 0.8f || whole) tongue = p.language;
            if (chance[found] > 0.8f) { std::lock_guard<std::mutex> lock(mutex); if (!anew) language = tongue; }
        } else {
            p.language = tongue.c_str();
        }
        if (hurry || whisper_full(ctx, p, sound.data(), int(sound.size()))) return "";
        std::string text;
        for (int i = 0; i < whisper_full_n_segments(ctx); i++) text += whisper_full_get_segment_text(ctx, i);
        return text;
    }

    struct Guess { size_t until = 0; bool ready = false; std::string text, language; };

    const char * prompt;
    std::string language;                           // of this command, once it is clear
    std::vector<float> job;
    Guess guess;
    Kind kind = PARTIAL;
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> hurry{false}, busy{false};
    bool waiting = false, anew = false, quit = false;
    std::thread thread;
};

int main(int argc, char ** argv) {
    if (argc < 3) return 2;
    whisper_log_set([](ggml_log_level, const char *, void *) {}, nullptr);
    ggml_backend_load_all();
    whisper_vad_context_params options = whisper_vad_default_context_params();
    options.n_threads = 1;
    options.use_gpu = false;
    whisper_vad_context * vad = whisper_vad_init_from_file_with_params(argv[2], options);
    if (!vad) { reply("{\"error\":\"The voice detector could not be loaded.\"}"); return 1; }
    Writer writer(argv[1], argc > 3 ? argv[3] : "");

    std::vector<float> sound;
    std::vector<int16_t> pcm;
    size_t seen = 0, first = 0, last = 0, frames = 0;       // looked at so far, where the speech is, and how much of it there is
    const auto forget = [&] { sound.clear(); seen = first = last = frames = 0; whisper_vad_reset_state(vad); };
    const auto spoken = [&] {                       // the speech with a third of a second around it
        const size_t room = RATE / 3;
        if (frames < 7) return std::vector<float>();        // a quarter of a second: a knock is no command
        return std::vector<float>(sound.begin() + (first > room ? first - room : 0), sound.begin() + std::min(sound.size(), last + room));
    };
    forget();
    unsigned char head[5];
    while (fread(head, 1, 5, stdin) == 5) {
        const uint32_t size = head[1] | head[2] << 8 | head[3] << 16 | uint32_t(head[4]) << 24;
        if (size > 2 * MOST) return 2;
        pcm.resize(size / 2);
        if (size % 2 || (size && fread(pcm.data(), 2, pcm.size(), stdin) != pcm.size())) return 2;
        switch (head[0]) {
        case 'a':
            if (sound.size() + pcm.size() > size_t(MOST)) break;
            for (int16_t s : pcm) sound.push_back(s / 32768.0f);
            for (; seen + FRAME <= sound.size(); seen += FRAME) {
                if (!whisper_vad_detect_speech_no_reset(vad, sound.data() + seen, FRAME) || !whisper_vad_n_probs(vad)) continue;
                const float chance = whisper_vad_probs(vad)[0];
                if (chance > 0.5f) { if (!last) first = seen; last = seen + FRAME; frames++; }
                char line[32];
                snprintf(line, sizeof line, "{\"speech\":%.3f}", chance);
                reply(line);
            }
            break;
        case 'p': writer.write(spoken(), Writer::PARTIAL, last); break;
        case 's': writer.write(spoken(), Writer::GUESS, last); break;
        case 'e': writer.write(spoken(), Writer::FINAL, last); forget(); break;
        case 'r': writer.forget(); forget(); break;
        default: return 2;
        }
    }
    whisper_vad_free(vad);
}
