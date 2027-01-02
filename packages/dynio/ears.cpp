// dynio-ears MODELS [NAMES [LANGUAGE]]
//
// Hears when somebody speaks and writes down what they said, in the language they said it in. It is a process of its own so that its
// memory is gone when it ends. MODELS is the folder with the models. NAMES: words that may come up, such as the names of the apps.
// LANGUAGE: the one of the last time, for a sound that could be either.
//
// Indonesian and English are written down by TinyASR: a third of a second for ten seconds of speech, so the words are there while they
// are still being said. For a short sentence that could be either language both are written, and who asked takes the one that makes
// sense. All other languages are left to Whisper, which knows about 100 and is slower; it is loaded when it is needed.
//
// stdin:  a letter, a 32-bit little-endian length and that many bytes.
//         a: 16 kHz mono 16-bit sound   p: write down what there is so far   e: the end, write it all down   r: forget it
//         s: it is quiet and this may be all: write it down as at the end. When e follows and nothing was said in between, the text is there
// stdout: {"speech":0.98} for every 32 ms, {"text":"...","language":"id","final":true}, also with "or":"...","or_language":"en"
#include <tinyasr.h>
#include <tinylid.h>
#include <whisper.h>
#include <ggml-backend.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

constexpr int RATE = WHISPER_SAMPLE_RATE, FRAME = 512, THREADS = 4, FEW = 2;     // FEW: TinyASR is not faster with more, and the others may go on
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

// What was written down: in the language it seems to be, and perhaps in the other one too.
struct Words { std::string text, language, other, other_language; };

// The words in TinyASR's list of {"text":"...","start":0.5,"end":0.9} objects. The strings are escaped as in JSON.
static void add_words(const char * json, std::string & out) {
    for (const char * at = json; (at = strstr(at, "\"text\":\"")); ) {
        at += 8;
        std::string word;
        for (; *at && *at != '"'; at++) {
            if (*at != '\\') { word += *at; continue; }
            at++;
            if (*at == 'n' || *at == 't' || *at == 'r') word += ' ';
            else if (*at == 'u') at += std::min<size_t>(4, strlen(at + 1));         // control characters: nothing that is spoken
            else if (*at) word += *at;
            if (!*at) break;
        }
        const char * end = at;
        while (*end && *end != '}') end++;
        const bool joined = std::string(at, end).find("\"join\":true") != std::string::npos;
        if (!out.empty() && !joined) out += ' ';
        out += word;
    }
}

static std::string content(const std::string & path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

class Writer {
public:
    Writer(const std::string & models, const char * names, const char * before) : models(models), names(names), before(before), thread([this] { run(); }) {}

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
        if (wish == PARTIAL && (busy || waiting || std::chrono::steady_clock::now() < rest)) return;
        if (wish == FINAL && guess.until == until && !anew) {
            if (guess.ready) { answer(guess.words, true); guess = {}; language.clear(); return; }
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
    static void answer(const Words & w, bool final) {
        reply("{\"text\":" + quoted(w.text) + ",\"language\":\"" + w.language + "\"" +
              (w.other.empty() ? "" : ",\"or\":" + quoted(w.other) + ",\"or_language\":\"" + w.other_language + "\"") + ",\"final\":" + (final ? "true}" : "false}"));
    }

    void run() {
        std::string silero = models + "/silero.onnx", fault[2];
        const char * files[] = {"/id.tzf", "/en.tzf"};
        std::thread second([&] { tiny[1] = load(files[1], silero, fault[1]); });      // side by side: the first words are waiting
        tiny[0] = load(files[0], silero, fault[0]);
        const std::string bytes = content(models + "/languages.bin"), vad = content(silero);
        ear = tinylid_load(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
        second.join();
        const bool good = tiny[0] && tiny[1] && ear && !tinylid_set_vad(ear, reinterpret_cast<const uint8_t *>(vad.data()), vad.size());
        if (good) tinylid_set_threads(ear, FEW);
        reply(good ? "{\"ready\":true}" : "{\"error\":\"The speech model could not be loaded.\"}");
        std::unique_lock<std::mutex> lock(mutex);
        while (good) {
            wake.wait(lock, [this] { return waiting || quit; });
            if (quit) break;
            std::vector<float> sound = std::move(job);
            const bool whole = kind != PARTIAL;
            if (anew) language.clear();
            waiting = hurry = anew = false;
            busy = true;
            std::string tongue = language;
            lock.unlock();
            const auto start = std::chrono::steady_clock::now();
            const Words words = sound.empty() ? Words() : transcribe(sound, whole, tongue);
            const auto end = std::chrono::steady_clock::now();
            lock.lock();
            busy = false;
            rest = end + 2 * (end - start);              // a long text takes longer to write: then it is shown less often
            if (hurry || quit) continue;
            if (!anew) language = tongue;
            answer(words, kind == FINAL);                // a guess may have become final meanwhile
            if (kind == FINAL) { guess = {}; language.clear(); }
            else if (kind == GUESS) { guess.words = words; guess.ready = true; }
        }
        lock.unlock();
        tinyasr_free(tiny[0]);
        tinyasr_free(tiny[1]);
        tinylid_free(ear);
        whisper_free(whisper);
    }

    tinyasr_models * load(const char * file, const std::string & silero, std::string & fault) {
        char why[256] = "";
        tinyasr_models * m = tinyasr_load_file((models + file).c_str(), silero.c_str(), why, sizeof why);
        if (m) tinyasr_set_threads(m, FEW);
        fault = why;
        return m;
    }

    // tongue: the language, when it is clear from before. It is set once it is clear.
    Words transcribe(const std::vector<float> & sound, bool whole, std::string & tongue) {
        const float seconds = float(sound.size()) / RATE;
        std::string now = tongue;
        float sure = 1;
        if (now.empty()) {
            std::tie(now, sure) = language_of(sound);
            // The less there is to hear, the surer it has to be.
            if (now != "id" && now != "en" && (seconds < 2 || sure < 0.9f)) { now = "en"; sure = 0; }
            if (sure < 0.6f && (before == "id" || before == "en")) now = before;
            if (sure > (seconds < 1.5f ? 0.97f : seconds < 3 ? 0.9f : 0.8f)) tongue = now;
        }
        if (now != "id" && now != "en") return {whole ? by_whisper(sound, now) : "", now, "", ""};
        Words out{by_tiny(sound, now), now, "", ""};
        if (whole && tongue.empty() && seconds < 8 && !hurry) {
            out.other_language = now == "id" ? "en" : "id";
            out.other = by_tiny(sound, out.other_language);
        }
        return out;
    }

    // The most likely language and how likely it is. Malay sounds like Indonesian, and is written by the same model.
    std::pair<std::string, float> language_of(const std::vector<float> & sound) {
        std::vector<float> chance(tinylid_num_languages(ear)), speech(sound.size());
        const int64_t n = tinylid_speech(ear, sound.data(), sound.size(), speech.data());
        if (n < RATE / 4 || tinylid_predict_parallel(ear, speech.data(), size_t(n), RATE, 0, chance.data())) return {"en", 0};
        std::map<std::string, float> sum;
        for (size_t i = 0; i < chance.size(); i++) {
            std::string code = tinylid_language(ear, uint32_t(i));
            code = code.substr(0, code.find('-'));
            sum[code == "ms" || code == "jv" || code == "su" ? "id" : code] += chance[i];
        }
        const auto best = std::max_element(sum.begin(), sum.end(), [](auto & a, auto & b) { return a.second < b.second; });
        if (best->first == "id" || best->first == "en") return {best->first, best->second / std::max(1e-6f, sum["id"] + sum["en"])};
        return *best;
    }

    std::string by_tiny(const std::vector<float> & sound, const std::string & tongue) {
        char why[256];
        std::string text;
        tinyasr_file * f = tinyasr_file_new(tiny[tongue == "en"], tongue.c_str(), 0, why, sizeof why);
        if (!f) return text;
        tinyasr_file_set_context(f, names, nullptr, nullptr, 0);
        tinyasr_file_push(f, sound.data(), sound.size());
        tinyasr_file_finish(f);
        for (const char * words; !hurry && (words = tinyasr_file_next(f)); ) add_words(words, text);
        tinyasr_file_free(f);
        return text;
    }

    std::string by_whisper(const std::vector<float> & sound, const std::string & tongue) {
        if (!whisper) {
            whisper_context_params options = whisper_context_default_params();
            options.use_gpu = false;
            whisper = whisper_init_from_file_with_params((models + "/whisper.bin").c_str(), options);
            if (!whisper) { reply("{\"error\":\"The speech model could not be loaded.\"}"); return ""; }
        }
        whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
        p.n_threads = THREADS;
        p.audio_ctx = steps_for(sound.size());
        p.print_progress = p.print_realtime = p.print_timestamps = false;
        p.no_timestamps = p.no_context = p.suppress_nst = true;
        p.temperature_inc = 0;                      // one try: a second one doubles the wait
        p.greedy.best_of = 1;
        p.max_tokens = 16 + 12 * int(sound.size() / RATE);      // nobody talks faster; a model that repeats itself is stopped
        p.initial_prompt = names;
        p.language = whisper_lang_id(tongue.c_str()) < 0 ? "auto" : tongue.c_str();
        p.abort_callback = [](void * self) { return static_cast<Writer *>(self)->hurry.load(); };
        p.abort_callback_user_data = this;
        if (whisper_full(whisper, p, sound.data(), int(sound.size()))) return "";
        std::string text;
        for (int i = 0; i < whisper_full_n_segments(whisper); i++) text += whisper_full_get_segment_text(whisper, i);
        return text;
    }

    struct Guess { size_t until = 0; bool ready = false; Words words; };

    const std::string models;
    const char * names;
    const std::string before;
    tinyasr_models * tiny[2] = {};                  // Indonesian and English
    TinylidModel * ear = nullptr;
    whisper_context * whisper = nullptr;
    std::string language;                           // of this command, once it is clear
    std::vector<float> job;
    Guess guess;
    Kind kind = PARTIAL;
    std::chrono::steady_clock::time_point rest;     // no words in between before this moment
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> hurry{false}, busy{false};
    bool waiting = false, anew = false, quit = false;
    std::thread thread;
};

int main(int argc, char ** argv) {
    if (argc < 2) return 2;
    const std::string models = argv[1];
    whisper_log_set([](ggml_log_level, const char *, void *) {}, nullptr);
    ggml_backend_load_all();
    whisper_vad_context_params options = whisper_vad_default_context_params();
    options.n_threads = 1;
    options.use_gpu = false;
    whisper_vad_context * vad = whisper_vad_init_from_file_with_params((models + "/vad.bin").c_str(), options);
    if (!vad) { reply("{\"error\":\"The voice detector could not be loaded.\"}"); return 1; }
    Writer writer(models, argc > 2 ? argv[2] : "", argc > 3 ? argv[3] : "");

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
