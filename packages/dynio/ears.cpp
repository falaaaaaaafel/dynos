// dynio-ears WHISPER-MODEL VAD-MODEL [PROMPT]
//
// Hears when somebody speaks and writes down what they said, in the language they said it in. It is a
// process of its own so that its memory is gone when it ends. whisper-cli would do, but it looks at 30
// seconds of sound to find the language of a two-second command; this looks at what was said only.
//
// stdin:  a letter, a 32-bit little-endian length and that many bytes.
//         a: 16 kHz mono 16-bit sound   p: write down what there is so far   e: the end, write it all down   r: forget it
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

    // A final request stops a partial one that is still being written. A partial request waits for nobody.
    void write(std::vector<float> sound, bool final) {
        std::lock_guard<std::mutex> lock(mutex);
        if (busy && !final) return;
        hurry = busy.load();
        job = std::move(sound);
        waiting = true;
        is_final = final;
        wake.notify_one();
    }

    void forget() {
        std::lock_guard<std::mutex> lock(mutex);
        hurry = busy.load();
        waiting = false;
        anew = true;
    }

private:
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
            const bool final = is_final;
            if (anew) language.clear();
            waiting = hurry = anew = false;
            busy = true;
            lock.unlock();
            const std::string text = sound.empty() ? "" : transcribe(ctx, sound, final);
            lock.lock();
            busy = false;
            if (!hurry && !quit)
                reply("{\"text\":" + quoted(text) + ",\"language\":\"" + language + "\",\"final\":" + (final ? "true}" : "false}"));
            if (final) language.clear();
        }
        whisper_free(ctx);
    }

    std::string transcribe(whisper_context * ctx, const std::vector<float> & sound, bool final) {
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
        if (language.empty()) {
            // Whisper sets the length of its window only when it starts to write, so let it start and stop at once.
            p.language = "en";
            p.encoder_begin_callback = [](whisper_context *, whisper_state *, void *) { return false; };
            whisper_full(ctx, p, sound.data(), int(sound.size()));
            p.encoder_begin_callback = nullptr;
            std::vector<float> chance(whisper_lang_max_id() + 1);
            const int found = whisper_lang_auto_detect(ctx, 0, THREADS, chance.data());
            if (found < 0) return "";
            p.language = whisper_lang_str(found);
            if (chance[found] > 0.8f || final) language = p.language;
        } else {
            p.language = language.c_str();
        }
        if (hurry || whisper_full(ctx, p, sound.data(), int(sound.size()))) return "";
        std::string text;
        for (int i = 0; i < whisper_full_n_segments(ctx); i++) text += whisper_full_get_segment_text(ctx, i);
        return text;
    }

    const char * prompt;
    std::string language;
    std::vector<float> job;
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> hurry{false}, busy{false};
    bool waiting = false, is_final = false, anew = false, quit = false;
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
        case 'p': writer.write(spoken(), false); break;
        case 'e': writer.write(spoken(), true); forget(); break;
        case 'r': writer.forget(); forget(); break;
        default: return 2;
        }
    }
    whisper_vad_free(vad);
}
