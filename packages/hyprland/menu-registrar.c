// com.canonical.AppMenu.Registrar: apps hand their menus to the desktop only when somebody owns this name. A window of
// Xwayland tells its number here; one of Wayland tells the compositor (dynos/WindowMenus.cpp). The desktop asks with GetMenus.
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

static int owner_changed(sd_bus_message *m, void *data, sd_bus_error *error) {
    const char *name, *before, *after;
    if (sd_bus_message_read(m, "sss", &name, &before, &after) >= 0 && !*after) {
        for (struct menu **at = &menus; *at;) {
            if (!strcmp((*at)->service, name))
                drop(at);
            else
                at = &(*at)->next;
        }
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
