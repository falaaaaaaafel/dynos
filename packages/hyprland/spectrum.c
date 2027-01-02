// The sound that plays, as a few bars: for the waves beside the Island. It listens to what the speakers get (never to a
// microphone), turns each piece of it into the strength of some bands between 50 Hz and 10 kHz, and forgets it.
//   spectrum [BARS [RATE]]    a line for each picture (at most RATE a second, 24 by itself): a digit 0-9 or a letter a-z for each bar
// While it is silent it says so once ("000…") and then nothing, and while nothing plays at all PipeWire does not even wake it.
// It ends with the one that reads it.
//
// Light: PipeWire hands over two channels at the rate that it has anyway; they are added up and thinned out to an eighth, and one
// small Fourier transform (512) is made for each picture.
#include <math.h>
#include <signal.h>
#include <spa/param/audio/format-utils.h>
#include <pipewire/pipewire.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>

#define N       512            // samples in one transform
#define THIN    2              // every so many samples become one
#define RATE    48000
#define LOWEST  50.f
#define HIGHEST 10000.f
#define MOST    16             // bars
#define FLOOR   -62.f          // dB below full scale that is nothing
#define TOP     -14.f          // and that is all of a bar
#define FALL    0.16f          // how much of its height a bar loses at most in one picture

static struct {
    struct pw_main_loop *loop;
    struct pw_stream    *stream;
    float                ring[N], window[N], re[N], im[N], turn[N], bar[MOST], sum, rate;
    int                  at, in, since, every, bars, first[MOST + 1], quiet;
} own;

static void plan(float rate) {                  // which lines of the transform belong to which bar
    own.rate = rate;
    for (int b = 0; b <= own.bars; b++) {
        int line   = (int)lroundf(LOWEST * powf(HIGHEST / LOWEST, (float)b / own.bars) * N / (rate / THIN));
        int before = b ? own.first[b - 1] + 1 : 1;
        own.first[b] = line < before ? before : line > N / 2 ? N / 2 : line;
    }
}

static void transform(void) {
    float *re = own.re, *im = own.im;
    for (int i = 1, j = 0; i < N; i++) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = re[i];
            re[i] = re[j], re[j] = t;
        }
    }
    memset(im, 0, sizeof own.im);
    for (int len = 2; len <= N; len <<= 1)
        for (int i = 0, step = N / len; i < N; i += len)
            for (int k = 0; k < len / 2; k++) {
                float c = own.turn[k * step], s = -own.turn[(k * step + N * 3 / 4) % N];
                float x = re[i + k + len / 2] * c - im[i + k + len / 2] * s, y = re[i + k + len / 2] * s + im[i + k + len / 2] * c;
                re[i + k + len / 2] = re[i + k] - x, im[i + k + len / 2] = im[i + k] - y;
                re[i + k] += x, im[i + k] += y;
            }
}

static void picture(void) {
    char  line[MOST + 2];
    int   any = 0;
    for (int i = 0; i < N; i++) own.re[i] = own.ring[(own.at + i) % N] * own.window[i];
    transform();
    for (int b = 0; b < own.bars; b++) {
        float most = 0;
        for (int k = own.first[b]; k < own.first[b + 1] || k == own.first[b]; k++) {
            float p = own.re[k] * own.re[k] + own.im[k] * own.im[k];
            if (p > most) most = p;
        }
        // Music has less the higher it is: 3 dB for each octave bring the bars on one level.
        float db  = 10.f * log10f(most * 16.f / ((float)N * N) + 1e-12f) + 3.f * (float)b / own.bars * log2f(HIGHEST / LOWEST) - 10.f;
        float now = (db - FLOOR) / (TOP - FLOOR);
        now       = now < 0 ? 0 : now > 1 ? 1 : now;
        own.bar[b] = now > own.bar[b] - FALL ? now : own.bar[b] - FALL;
        int step   = (int)lroundf(own.bar[b] * 35);
        line[b]    = (char)(step < 10 ? '0' + step : 'a' + step - 10);
        any |= step;
    }
    line[own.bars] = '\n', line[own.bars + 1] = 0;
    if (!any && own.quiet) return;
    own.quiet = !any;
    if (fputs(line, stdout) < 0 || fflush(stdout)) pw_main_loop_quit(own.loop);
}

static void heard(void *data) {
    (void)data;
    struct pw_buffer *b = pw_stream_dequeue_buffer(own.stream);
    if (!b) return;
    struct spa_data *d = &b->buffer->datas[0];
    if (d->data && d->chunk->size) {
        const float *s = SPA_PTROFF(d->data, d->chunk->offset, const float);
        for (uint32_t n = d->chunk->size / sizeof(float); n; n--) {
            own.sum += *s++;
            if (++own.in < THIN) continue;
            own.ring[own.at] = own.sum / THIN;
            own.at           = (own.at + 1) % N, own.in = 0, own.sum = 0;
            own.since++;
        }
        if (own.since >= own.every) own.since %= own.every, picture();
    }
    pw_stream_queue_buffer(own.stream, b);
}

static void formed(void *data, uint32_t id, const struct spa_pod *param) {
    (void)data;
    struct spa_audio_info_raw info = { 0 };
    if (!param || id != SPA_PARAM_Format || spa_format_audio_raw_parse(param, &info) < 0 || !info.rate) return;
    own.every = own.every * (int)info.rate / (int)own.rate;
    plan((float)info.rate);
}

static void changed(void *data, enum pw_stream_state old, enum pw_stream_state state, const char *error) {
    (void)data, (void)old, (void)error;
    if (state == PW_STREAM_STATE_ERROR || (state == PW_STREAM_STATE_UNCONNECTED && old != PW_STREAM_STATE_UNCONNECTED)) pw_main_loop_quit(own.loop);
    if (state == PW_STREAM_STATE_PAUSED && !own.quiet) {          // nothing plays any more
        memset(own.ring, 0, sizeof own.ring), memset(own.bar, 0, sizeof own.bar);
        picture();
    }
}

static const struct pw_stream_events events = { PW_VERSION_STREAM_EVENTS, .process = heard, .param_changed = formed, .state_changed = changed };

static void end(void *data, int number) {
    (void)data, (void)number;
    pw_main_loop_quit(own.loop);
}

int main(int argc, char **argv) {
    int a = argc > 1 ? atoi(argv[1]) : 0, r = argc > 2 ? atoi(argv[2]) : 0;
    own.bars  = a >= 1 && a <= MOST ? a : 5;
    r         = r >= 1 && r <= 24 ? r : 24;
    own.every = RATE / THIN / r;
    own.quiet = 1;
    for (int i = 0; i < N; i++) own.window[i] = .5f - .5f * cosf(6.2831853f * i / N), own.turn[i] = cosf(6.2831853f * i / N);
    plan(RATE);

    prctl(PR_SET_PDEATHSIG, SIGTERM);
    pw_init(NULL, NULL);
    own.loop = pw_main_loop_new(NULL);
    if (!own.loop) return 1;
    pw_loop_add_signal(pw_main_loop_get_loop(own.loop), SIGTERM, end, NULL);
    pw_loop_add_signal(pw_main_loop_get_loop(own.loop), SIGINT, end, NULL);
    signal(SIGPIPE, SIG_IGN);

    own.stream = pw_stream_new_simple(pw_main_loop_get_loop(own.loop), "dynos-spectrum",
        pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Capture", PW_KEY_MEDIA_ROLE, "DSP", PW_KEY_APP_NAME, "dynOS waves",
                          PW_KEY_STREAM_CAPTURE_SINK, "true", PW_KEY_STREAM_MONITOR, "true", PW_KEY_NODE_PASSIVE, "true", PW_KEY_NODE_LATENCY, "2048/48000", NULL),
        &events, NULL);
    if (!own.stream) return 1;

    uint8_t                room[512];
    struct spa_pod_builder build     = SPA_POD_BUILDER_INIT(room, sizeof room);
    const struct spa_pod * params[1] = { spa_format_audio_raw_build(&build, SPA_PARAM_EnumFormat,
        &SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .channels = 1)) };
    if (pw_stream_connect(own.stream, PW_DIRECTION_INPUT, PW_ID_ANY, PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS, params, 1) < 0) return 1;
    pw_main_loop_run(own.loop);
    pw_stream_destroy(own.stream);
    pw_main_loop_destroy(own.loop);
    pw_deinit();
    return 0;
}
