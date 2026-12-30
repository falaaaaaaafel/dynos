// com.canonical.AppMenu.Registrar: apps hand their menus to the desktop only when somebody owns this name. A window of
// Xwayland tells its number here; one of Wayland tells the compositor (dynos/WindowMenus.cpp). The desktop asks with GetMenus.
// com.canonical.Unity: apps say how many messages are unread and how far they are only when somebody owns that name. What they
// say goes into $XDG_RUNTIME_DIR/dynos-badges.json, which the Dock reads (shell/desktop/Badges.qml).
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <systemd/sd-bus.h>

#define NAME "com.canonical.AppMenu.Registrar"

struct menu {
    struct menu *next;
    uint32_t     window;
    char        *service, *path;
};
static struct menu *menus;

static void drop(struct menu **at) {
    struct menu *old = *at;
    *at = old->next;
    free(old->service);
    free(old->path);
    free(old);
}

static struct menu **find(uint32_t window) {
    struct menu **at = &menus;
    while (*at && (*at)->window != window)
        at = &(*at)->next;
    return at;
}

static int register_window(sd_bus_message *m, void *data, sd_bus_error *error) {
    uint32_t    window;
    const char *path, *service = sd_bus_message_get_sender(m);
    int         r = sd_bus_message_read(m, "uo", &window, &path);
    if (r < 0)
        return r;
    struct menu **at = find(window);
    if (*at)
        drop(at);
    struct menu *new = calloc(1, sizeof *new);
    if (!new || !(new->service = strdup(service)) || !(new->path = strdup(path))) {
        if (new)
            free(new->service);
        free(new);
        return -ENOMEM;
    }
    new->window = window;
    new->next   = menus;
    menus       = new;
    sd_bus_emit_signal(sd_bus_message_get_bus(m), "/com/canonical/AppMenu/Registrar", NAME, "WindowRegistered", "uso", window, service, path);
    return sd_bus_reply_method_return(m, "");
}

static int unregister_window(sd_bus_message *m, void *data, sd_bus_error *error) {
    uint32_t window;
    int      r = sd_bus_message_read(m, "u", &window);
    if (r < 0)
        return r;
    struct menu **at = find(window);
    if (*at && !strcmp((*at)->service, sd_bus_message_get_sender(m))) {
        drop(at);
        sd_bus_emit_signal(sd_bus_message_get_bus(m), "/com/canonical/AppMenu/Registrar", NAME, "WindowUnregistered", "u", window);
    }
    return sd_bus_reply_method_return(m, "");
}

static int get_menu(sd_bus_message *m, void *data, sd_bus_error *error) {
    uint32_t window;
    int      r = sd_bus_message_read(m, "u", &window);
    if (r < 0)
        return r;
    struct menu *one = *find(window);
    if (!one)
        return sd_bus_error_setf(error, "com.canonical.AppMenu.Error", "Window %u has no menu.", window);
    return sd_bus_reply_method_return(m, "so", one->service, one->path);
}

static int get_menus(sd_bus_message *m, void *data, sd_bus_error *error) {
    sd_bus_message *reply = NULL;
    int             r     = sd_bus_message_new_method_return(m, &reply);
    if (r >= 0)
        r = sd_bus_message_open_container(reply, 'a', "(uso)");
    for (struct menu *one = menus; one && r >= 0; one = one->next)
        r = sd_bus_message_append(reply, "(uso)", one->window, one->service, one->path);
    if (r >= 0)
        r = sd_bus_message_close_container(reply);
    if (r >= 0)
        r = sd_bus_send(NULL, reply, NULL);
    sd_bus_message_unref(reply);
    return r;
}

struct badge {
    struct badge *next;
    char         *sender, app[128];
    int64_t       count;
    double        progress;
    int           counts, moves, urgent;
};
static struct badge *badges;

static void tell_badges(void) {
    const char *dir = getenv("XDG_RUNTIME_DIR");
    char        path[512], fresh[520];
    if (!dir || snprintf(path, sizeof path, "%s/dynos-badges.json", dir) >= (int)sizeof path)
        return;
    snprintf(fresh, sizeof fresh, "%s.new", path);
    FILE *out = fopen(fresh, "w");
    if (!out)
        return;
    fputc('{', out);
    for (struct badge *one = badges; one; one = one->next) {
        int percent = one->moves ? (int)(one->progress * 100 + 0.5) : -1;
        fprintf(out, "%s\"%s\":{\"count\":%lld,\"percent\":%d,\"urgent\":%s}", one == badges ? "" : ",", one->app, one->counts ? (long long)one->count : 0LL, percent, one->urgent ? "true" : "false");
    }
    fputs("}\n", out);
    if (fclose(out) || rename(fresh, path))
        remove(fresh);
}

// The value of a variant, whatever kind of number the app chose.
static int number(sd_bus_message *m, double *out) {
    char        kind;
    const char *inside;
    int         r = sd_bus_message_peek_type(m, &kind, &inside);
    if (r < 0 || kind != 'v' || strlen(inside) != 1 || !strchr("xtiunqdb", *inside))
        return sd_bus_message_skip(m, "v") < 0 ? -EINVAL : 0;
    union { int64_t x; uint64_t t; int32_t i; uint32_t u; int16_t n; uint16_t q; double d; int b; } is = {0};
    r = sd_bus_message_read(m, "v", inside, &is);
    if (r < 0)
        return r;
    switch (*inside) {
        case 'x': *out = (double)is.x; break;
        case 't': *out = (double)is.t; break;
        case 'i': *out = is.i; break;
        case 'u': *out = is.u; break;
        case 'n': *out = is.n; break;
        case 'q': *out = is.q; break;
        case 'd': *out = is.d; break;
        default: *out = is.b;
    }
    return 1;
}

static int launcher_update(sd_bus_message *m, void *data, sd_bus_error *error) {
    const char *uri, *sender = sd_bus_message_get_sender(m);
    if (!sender || sd_bus_message_read(m, "s", &uri) < 0 || strncmp(uri, "application://", 14))
        return 0;
    uri += 14;
    size_t long_ = strlen(uri);
    if (long_ > 8 && !strcmp(uri + long_ - 8, ".desktop"))
        long_ -= 8;
    // It goes into a file of another program: only what a .desktop file may be called.
    if (!long_ || long_ >= sizeof badges->app || strspn(uri, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") < long_)
        return 0;
    struct badge *one = badges;
    int           many = 0;
    while (one && (strlen(one->app) != long_ || strncmp(one->app, uri, long_)))
        one = one->next, ++many;
    if (!one) {
        if (many >= 64 || !(one = calloc(1, sizeof *one)))
            return 0;
        memcpy(one->app, uri, long_);
        one->next = badges;
        badges    = one;
    }
    if (!one->sender || strcmp(one->sender, sender)) {
        free(one->sender);
        if (!(one->sender = strdup(sender)))
            return 0;
    }
    if (sd_bus_message_enter_container(m, 'a', "{sv}") < 0)
        return 0;
    struct badge was = *one;
    while (sd_bus_message_enter_container(m, 'e', "sv") > 0) {
        const char *key;
        double      value = 0;
        if (sd_bus_message_read(m, "s", &key) < 0 || number(m, &value) < 0)
            break;
        if (!strcmp(key, "count"))
            one->count = value > 0 && value < 1e9 ? (int64_t)value : 0;
        else if (!strcmp(key, "count-visible"))
            one->counts = value != 0;
        else if (!strcmp(key, "progress"))
            one->progress = value > 0 ? (value < 1 ? value : 1) : 0; // NaN too becomes 0
        else if (!strcmp(key, "progress-visible"))
            one->moves = value != 0;
        else if (!strcmp(key, "urgent"))
            one->urgent = value != 0;
        sd_bus_message_exit_container(m);
    }
    if (one->count != was.count || one->counts != was.counts || one->moves != was.moves || one->urgent != was.urgent || (int)(one->progress * 100 + 0.5) != (int)(was.progress * 100 + 0.5))
        tell_badges();
    return 0;
}

static int owner_changed(sd_bus_message *m, void *data, sd_bus_error *error) {
    const char *name, *before, *after;
    if (sd_bus_message_read(m, "sss", &name, &before, &after) >= 0 && !*after) {
        for (struct menu **at = &menus; *at;) {
            if (!strcmp((*at)->service, name))
                drop(at);
            else
                at = &(*at)->next;
        }
        int fewer = 0;
        for (struct badge **at = &badges; *at;) {
            if ((*at)->sender && !strcmp((*at)->sender, name)) {
                struct badge *old = *at;
                *at               = old->next;
                free(old->sender);
                free(old);
                fewer = 1;
            } else
                at = &(*at)->next;
        }
        if (fewer)
            tell_badges();
    }
    return 0;
}

static const sd_bus_vtable TABLE[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("RegisterWindow", "uo", "", register_window, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("UnregisterWindow", "u", "", unregister_window, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("GetMenuForWindow", "u", "so", get_menu, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("GetMenus", "", "a(uso)", get_menus, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_SIGNAL("WindowRegistered", "uso", 0),
    SD_BUS_SIGNAL("WindowUnregistered", "u", 0),
    SD_BUS_VTABLE_END,
};

int main(void) {
    sd_bus *bus = NULL;
    int     r   = sd_bus_open_user(&bus);
    if (r >= 0)
        r = sd_bus_add_object_vtable(bus, NULL, "/com/canonical/AppMenu/Registrar", NAME, TABLE, NULL);
    if (r >= 0)
        r = sd_bus_match_signal(bus, NULL, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "NameOwnerChanged", owner_changed, NULL);
    if (r >= 0)
        r = sd_bus_match_signal(bus, NULL, NULL, NULL, "com.canonical.Unity.LauncherEntry", "Update", launcher_update, NULL);
    tell_badges(); // the Dock watches this file, so there has to be one
    if (r >= 0)
        sd_bus_request_name(bus, "com.canonical.Unity", 0); // without it there are no badges, but still menus
    if (r >= 0)
        r = sd_bus_request_name(bus, NAME, 0);
    while (r >= 0) {
        r = sd_bus_process(bus, NULL);
        if (r == 0)
            r = sd_bus_wait(bus, UINT64_MAX);
    }
    fprintf(stderr, "dynos-menu-registrar: %s\n", strerror(-r));
    sd_bus_unref(bus);
    return 1;
}
