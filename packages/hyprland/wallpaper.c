// The wallpaper of one screen. It hands the compositor the finished picture once and keeps nothing: no window of the graphics
// chip with its two or three buffers, no texture, no copy. The island's own window for it held 130 MB for a picture that stands still.
//
//   wallpaper SCREEN          reads lines from stdin, one for each picture, and ends with stdin:
//   WIDTH HEIGHT FADE_MS FILL COLOUR DIM PATH     in dots of the desktop; the path may be empty (only the colour) and holds the rest
//
// It writes "shown" when a picture is there, and "failed PATH" when it cannot be read (then the one before stays).
// The picture is painted by wallpaper-paint, which ends at once and takes all the memory it needed along.
// With DYNOS_LOCK_PICTURES, a folder, the same picture is kept there for the lock screen: SCREEN.jpg, and SCREEN.conf, which hyprlock reads.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include "alpha-modifier-v1.h"
#include "fractional-scale-v1.h"
#include "viewporter.h"
#include "wlr-layer-shell-unstable-v1.h"

#ifndef PAINT
#define PAINT "/usr/lib/dynos/wallpaper-paint"
#endif

typedef struct {
    int  width, height, fade;
    char fill[16], colour[16], dim[16], path[4096];
} Wish;

typedef struct Screen {
    struct wl_output *output;
    char              name[64];
    struct Screen    *next;
} Screen;

typedef struct Picture {
    Wish                             wish;
    struct wl_surface               *surface;
    struct zwlr_layer_surface_v1    *layer;
    struct wp_viewport              *view;
    struct wp_fractional_scale_v1   *fraction;
    struct wp_alpha_modifier_surface_v1 *alpha;
    struct wl_buffer                *buffer;
    int                              scale;      // in parts of 120, as Wayland counts them
    int                              made;       // the scale it was painted at
    bool                             configured, shown;
    double                           began;      // when it started to come, 0: not yet
} Picture;

static struct wl_display                      *display;
static struct wl_compositor                   *compositor;
static struct wl_shm                          *shm;
static struct zwlr_layer_shell_v1             *shell;
static struct wp_viewporter                   *viewporter;
static struct wp_fractional_scale_manager_v1  *fractions;
static struct wp_alpha_modifier_v1            *alphas;
static Screen                                 *screens;
static const char                             *wanted;
static Picture                                *now, *coming; // the one that lies there, and the one that comes over it
static bool                                    ending;

static double seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void drop(Picture *p) {
    if (!p) return;
    if (p->buffer) wl_buffer_destroy(p->buffer);
    if (p->alpha) wp_alpha_modifier_surface_v1_destroy(p->alpha);
    if (p->fraction) wp_fractional_scale_v1_destroy(p->fraction);
    if (p->view) wp_viewport_destroy(p->view);
    zwlr_layer_surface_v1_destroy(p->layer);
    wl_surface_destroy(p->surface);
    free(p);
}

// The compositor has its own copy now.
static void released(void *data, struct wl_buffer *buffer) {
    Picture *p = data;
    if (p->buffer == buffer) p->buffer = NULL;
    wl_buffer_destroy(buffer);
}
static const struct wl_buffer_listener buffer_does = {released};

// The lock screen shows what lies on the desktop now. Nobody waits for that: a grandchild does it, so there is nothing to clean up either.
static void keep(int memory, int width, int height) {
    const char *folder = getenv("DYNOS_LOCK_PICTURES");
    if (!folder || *folder != '/' || strchr(wanted, '/')) return;
    const pid_t child = fork();
    if (child == 0) {
        if (fork() == 0) {
            char a[16], b[16], picture[4096], conf[4096], next[4096];
            snprintf(a, sizeof a, "%d", width); snprintf(b, sizeof b, "%d", height);
            if (snprintf(picture, sizeof picture, "%s/%s.jpg", folder, wanted) >= (int)sizeof picture) _exit(1);
            snprintf(conf, sizeof conf, "%s/%s.conf", folder, wanted);
            snprintf(next, sizeof next, "%s/.%s.%d", folder, wanted, getpid());
            FILE *f = fopen(next, "w");
            if (!f) _exit(1);
            fprintf(f, "background {\n    monitor = %s\n    path = %s\n    color = rgb(12151C)\n}\n", wanted, picture);
            if (fclose(f) || rename(next, conf)) { unlink(next); _exit(1); }
            nice(10);
            dup2(memory, 0);
            execl(getenv("DYNOS_PAINT") ?: PAINT, "wallpaper-paint", a, b, picture, NULL);
        }
        _exit(0);
    }
    while (child > 0 && waitpid(child, NULL, 0) < 0 && errno == EINTR) {}
}

static struct wl_buffer *paint(const Wish *w, int width, int height, double scale) {
    const int size = width * height * 4, memory = memfd_create("wallpaper", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (memory < 0) return NULL;
    if (ftruncate(memory, size) < 0) { close(memory); return NULL; }
    fcntl(memory, F_ADD_SEALS, F_SEAL_SHRINK);
    char a[16], b[16], c[24];
    snprintf(a, sizeof a, "%d", width); snprintf(b, sizeof b, "%d", height); snprintf(c, sizeof c, "%.6f", scale);
    const pid_t child = fork();
    if (child == 0) {
        dup2(memory, 0); // the one descriptor it needs, and without the flag that would close it
        execl(getenv("DYNOS_PAINT") ?: PAINT, "wallpaper-paint", a, b, c, w->fill, w->colour, w->dim, w->path, NULL);
        _exit(127);
    }
    int end = -1;
    while (child > 0 && waitpid(child, &end, 0) < 0 && errno == EINTR) {}
    struct wl_buffer *buffer = NULL;
    if (child > 0 && WIFEXITED(end) && WEXITSTATUS(end) == 0) {
        struct wl_shm_pool *pool = wl_shm_create_pool(shm, memory, size);
        buffer = wl_shm_pool_create_buffer(pool, 0, width, height, width * 4, WL_SHM_FORMAT_XRGB8888);
        wl_shm_pool_destroy(pool);
        keep(memory, width, height);
    }
    close(memory);
    return buffer;
}

static void set_alpha(Picture *p, double part) {
    if (p->alpha) wp_alpha_modifier_surface_v1_set_multiplier(p->alpha, (uint32_t)(fmin(fmax(part, 0), 1) * UINT32_MAX));
}

static void step(void *data, struct wl_callback *frame, uint32_t time);
static const struct wl_callback_listener frame_does = {step};

// OutCubic, as the island's: quick at first, and it settles.
static void step(void *data, struct wl_callback *frame, uint32_t time) {
    (void)time;
    if (frame) wl_callback_destroy(frame);
    Picture *p = data;
    if (p != coming) return;
    const double part = p->wish.fade > 0 ? (seconds() - p->began) * 1000 / p->wish.fade : 1, left = 1 - fmin(part, 1);
    set_alpha(p, 1 - left * left * left);
    if (part < 1) wl_callback_add_listener(wl_surface_frame(p->surface), &frame_does, p);
    wl_surface_commit(p->surface);
    if (part >= 1) { drop(now); now = p; coming = NULL; }
}

static void show(Picture *p) {
    const double scale = p->scale / 120.0;
    const int    width = round(p->wish.width * scale), height = round(p->wish.height * scale);
    if (p->buffer) { wl_buffer_destroy(p->buffer); p->buffer = NULL; }
    p->buffer = paint(&p->wish, width, height, scale);
    p->made   = p->scale;
    if (!p->buffer) {
        printf("failed %s\n", p->wish.path); fflush(stdout);
        if (now) { // the one before stays
            if (p == coming) { coming = NULL; drop(p); }
            return;
        }
        p->wish.path[0] = 0; // or at least the colour
        if (!(p->buffer = paint(&p->wish, width, height, scale))) { ending = true; return; }
    }
    wl_buffer_add_listener(p->buffer, &buffer_does, p);
    struct wl_region *all = wl_compositor_create_region(compositor);
    wl_region_add(all, 0, 0, p->wish.width, p->wish.height);
    wl_surface_set_opaque_region(p->surface, all);
    wl_region_destroy(all);
    wp_viewport_set_destination(p->view, p->wish.width, p->wish.height);
    wl_surface_attach(p->surface, p->buffer, 0, 0);
    wl_surface_damage_buffer(p->surface, 0, 0, width, height);
    if (p == coming) {
        p->began = seconds();
        if (!now) p->wish.fade = 0; // over nothing there is nothing to blend with
        step(p, NULL, 0);
    } else
        wl_surface_commit(p->surface);
    if (!p->shown) { p->shown = true; printf("shown\n"); fflush(stdout); }
}

static void configured(void *data, struct zwlr_layer_surface_v1 *layer, uint32_t serial, uint32_t width, uint32_t height) {
    (void)width; (void)height; // it says its size itself: it may be larger than the screen
    ((Picture *)data)->configured = true;
    zwlr_layer_surface_v1_ack_configure(layer, serial);
}
static void closed(void *data, struct zwlr_layer_surface_v1 *layer) { (void)data; (void)layer; ending = true; } // the screen is gone
static const struct zwlr_layer_surface_v1_listener layer_does = {configured, closed};

static void scaled(void *data, struct wp_fractional_scale_v1 *fraction, uint32_t scale) { (void)fraction; ((Picture *)data)->scale = scale; }
static const struct wp_fractional_scale_v1_listener fraction_does = {scaled};

static void begin(const Wish *w) {
    Screen *s = screens;
    while (s && strcmp(s->name, wanted)) s = s->next;
    if (!s) { fprintf(stderr, "wallpaper: there is no screen %s\n", wanted); ending = true; return; }
    if (coming) { drop(now); now = coming; coming = NULL; set_alpha(now, 1); } // the one that was coming is there at once
    Picture *p = calloc(1, sizeof *p);
    p->wish = *w; p->scale = 120;
    p->surface = wl_compositor_create_surface(compositor);
    p->layer   = zwlr_layer_shell_v1_get_layer_surface(shell, p->surface, s->output, ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, "dynoshell-wallpaper");
    zwlr_layer_surface_v1_add_listener(p->layer, &layer_does, p);
    zwlr_layer_surface_v1_set_anchor(p->layer, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT);
    zwlr_layer_surface_v1_set_size(p->layer, w->width, w->height);
    zwlr_layer_surface_v1_set_exclusive_zone(p->layer, -1); // it lies behind everything
    zwlr_layer_surface_v1_set_keyboard_interactivity(p->layer, 0);
    struct wl_region *none = wl_compositor_create_region(compositor); // and no pointer reaches it
    wl_surface_set_input_region(p->surface, none);
    wl_region_destroy(none);
    p->view = wp_viewporter_get_viewport(viewporter, p->surface);
    if (alphas) p->alpha = wp_alpha_modifier_v1_get_surface(alphas, p->surface);
    if (fractions) {
        p->fraction = wp_fractional_scale_manager_v1_get_fractional_scale(fractions, p->surface);
        wp_fractional_scale_v1_add_listener(p->fraction, &fraction_does, p);
    }
    wl_surface_commit(p->surface);
    coming = p;
}

static void named(void *data, struct wl_output *output, const char *name) { (void)output; snprintf(((Screen *)data)->name, 64, "%s", name); }
// What else a screen tells is of no use here.
static void no_place(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t w, int32_t h, int32_t s, const char *a, const char *b, int32_t t) {}
static void no_mode(void *d, struct wl_output *o, uint32_t f, int32_t w, int32_t h, int32_t r) {}
static void no_end(void *d, struct wl_output *o) {}
static void no_scale(void *d, struct wl_output *o, int32_t s) {}
static void no_words(void *d, struct wl_output *o, const char *s) {}
static const struct wl_output_listener output_does = {no_place, no_mode, no_end, no_scale, named, no_words};

static void offered(void *data, struct wl_registry *r, uint32_t id, const char *what, uint32_t version) {
    (void)data;
#define TAKE(where, interface, most) if (!strcmp(what, interface.name)) where = wl_registry_bind(r, id, &interface, version < most ? version : most)
    TAKE(compositor, wl_compositor_interface, 4);
    TAKE(shm, wl_shm_interface, 1);
    TAKE(shell, zwlr_layer_shell_v1_interface, 3);
    TAKE(viewporter, wp_viewporter_interface, 1);
    TAKE(fractions, wp_fractional_scale_manager_v1_interface, 1);
    TAKE(alphas, wp_alpha_modifier_v1_interface, 1);
    if (!strcmp(what, wl_output_interface.name) && version >= 4) {
        Screen *s = calloc(1, sizeof *s);
        s->output = wl_registry_bind(r, id, &wl_output_interface, 4); s->next = screens; screens = s;
        wl_output_add_listener(s->output, &output_does, s);
    }
}
static void gone(void *data, struct wl_registry *r, uint32_t id) {} // the layer on it hears of it: closed()
static const struct wl_registry_listener registry_does = {offered, gone};

static bool understood(char *line, Wish *w) {
    int at = 0;
    line[strcspn(line, "\n")] = 0;
    if (sscanf(line, "%d %d %d %15s %15s %15s %n", &w->width, &w->height, &w->fade, w->fill, w->colour, w->dim, &at) < 6 || !at) return false;
    snprintf(w->path, sizeof w->path, "%s", line + at);
    return w->width > 0 && w->height > 0 && w->width <= 32767 && w->height <= 32767;
}

int main(int count, char **words) {
    if (count != 2) { fprintf(stderr, "wallpaper SCREEN\n"); return 2; }
    wanted = words[1];
    signal(SIGPIPE, SIG_IGN);
    if (!(display = wl_display_connect(NULL))) { fprintf(stderr, "wallpaper: no compositor\n"); return 1; }
    wl_registry_add_listener(wl_display_get_registry(display), &registry_does, NULL);
    wl_display_roundtrip(display); wl_display_roundtrip(display);
    if (!compositor || !shm || !shell || !viewporter) { fprintf(stderr, "wallpaper: this compositor lacks a part\n"); return 1; }

    static char text[8192]; size_t held = 0;
    struct pollfd wait[2] = {{wl_display_get_fd(display), POLLIN, 0}, {0, POLLIN, 0}};
    while (!ending) {
        while (wl_display_prepare_read(display)) wl_display_dispatch_pending(display);
        wl_display_flush(display);
        if (poll(wait, 2, -1) < 0 && errno != EINTR) { wl_display_cancel_read(display); break; }
        if (wait[0].revents & POLLIN) { if (wl_display_read_events(display) < 0) break; } else wl_display_cancel_read(display);
        if (wait[0].revents & (POLLHUP | POLLERR)) break;
        if (wl_display_dispatch_pending(display) < 0) break;
        if (wait[1].revents & (POLLIN | POLLHUP)) {
            const ssize_t got = read(0, text + held, sizeof text - 1 - held);
            if (got <= 0) break; // whoever wanted it is gone
            text[held += got] = 0;
            char *last = NULL, *line = text; // of several wishes only the last one counts
            for (char *end; (end = strchr(line, '\n')); line = end + 1) { *end = 0; last = line; }
            Wish w = {0};
            if (last && understood(last, &w)) begin(&w); else if (last) fprintf(stderr, "wallpaper: not understood: %s\n", last);
            held = strlen(line); memmove(text, line, held + 1);
            if (held == sizeof text - 1) held = 0;
        }
        // When it knows how large and how fine it is to be, it is painted; again when the screen gets another scale.
        if (coming && coming->configured && !coming->made) { wl_display_roundtrip(display); if (coming) show(coming); }
        else if (!coming && now && now->made && now->made != now->scale) show(now);
    }
    return 0;
}
