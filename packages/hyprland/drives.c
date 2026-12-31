// Disks that somebody plugs in. As on a Mac each of them is ready at once: UDisks2 mounts it, and what there is goes into
// $XDG_RUNTIME_DIR/dynos-drives.json, which the desktop reads (shell/desktop/Drives.qml). One that is pulled out while it is
// still in use gets a word about it. A disk that was ejected stays so until it is plugged in again.
//   drives              for the whole session
//   drives eject PATH   everything on the device of this file system, PATH: its object of UDisks2
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <systemd/sd-bus.h>

#define UDISKS "org.freedesktop.UDisks2"
#define BLOCK UDISKS ".Block"
#define FILES UDISKS ".Filesystem"
#define DRIVE UDISKS ".Drive"

struct disk {
    struct disk *next;
    char        *path, *name, *label, *mount, *drive, *usage;
    char        *link;                                 // of a drive: usb, sdio, ...
    uint64_t     size;
    int          files, hidden, own, asks;             // a file system; not for people; of the computer itself; wants to be mounted
    int          ejects, stops, disc;                  // of a drive
    int          left;                                 // it was unmounted on purpose
};
static struct disk *disks;
static int          stale = 1;

static void keep(char **at, const char *value) {
    free(*at);
    *at = value && *value ? strdup(value) : NULL;
}
static void drop(struct disk *all) {
    while (all) {
        struct disk *next = all->next;
        free(all->path), free(all->name), free(all->label), free(all->mount), free(all->drive), free(all->usage), free(all->link), free(all);
        all = next;
    }
}
static struct disk *find(struct disk *all, const char *path) {
    while (all && (!path || strcmp(all->path, path)))
        all = all->next;
    return all;
}

// One property: what is not known here is left out.
static int property(sd_bus_message *m, struct disk *d) {
    const char *key, *type, *text;
    char        kind;
    int         yes, r = sd_bus_message_read(m, "s", &key);
    if (r < 0 || (r = sd_bus_message_peek_type(m, &kind, &type)) < 0)
        return r;
    struct { const char *key; char **text; int *yes; } const all[] = {
        {"HintName", &d->name, NULL}, {"IdLabel", &d->label, NULL}, {"IdUsage", &d->usage, NULL}, {"Drive", &d->drive, NULL}, {"ConnectionBus", &d->link, NULL},
        {"HintIgnore", NULL, &d->hidden}, {"HintSystem", NULL, &d->own}, {"HintAuto", NULL, &d->asks}, {"Ejectable", NULL, &d->ejects}, {"CanPowerOff", NULL, &d->stops}, {"Optical", NULL, &d->disc},
    };
    for (size_t i = 0; i < sizeof all / sizeof *all; ++i) {
        if (strcmp(key, all[i].key))
            continue;
        if (all[i].text && (!strcmp(type, "s") || !strcmp(type, "o"))) {
            if ((r = sd_bus_message_read(m, "v", type, &text)) >= 0)
                keep(all[i].text, text);
            return r;
        }
        if (all[i].yes && !strcmp(type, "b")) {
            if ((r = sd_bus_message_read(m, "v", type, &yes)) >= 0)
                *all[i].yes = yes;
            return r;
        }
    }
    if (!strcmp(key, "Size") && !strcmp(type, "t"))
        return sd_bus_message_read(m, "v", type, &d->size);
    if (!strcmp(key, "MountPoints") && !strcmp(type, "aay")) { // names as the kernel has them: bytes that end with a zero
        const void *bytes;
        size_t      many;
        if ((r = sd_bus_message_enter_container(m, 'v', type)) < 0 || (r = sd_bus_message_enter_container(m, 'a', "ay")) < 0)
            return r;
        while ((r = sd_bus_message_read_array(m, 'y', &bytes, &many)) > 0)
            if (!d->mount && many > 1)
                d->mount = strndup(bytes, many);
        if (r < 0 || (r = sd_bus_message_exit_container(m)) < 0)
            return r;
        return sd_bus_message_exit_container(m);
    }
    return sd_bus_message_skip(m, "v");
}

static int read_all(sd_bus_message *m, struct disk **out) {
    const char *path, *interface;
    int         r = sd_bus_message_enter_container(m, 'a', "{oa{sa{sv}}}");
    while (r >= 0 && (r = sd_bus_message_enter_container(m, 'e', "oa{sa{sv}}")) > 0) {
        struct disk *d = calloc(1, sizeof *d);
        if (!d)
            return -ENOMEM;
        d->next = *out, *out = d;
        if ((r = sd_bus_message_read(m, "o", &path)) < 0)
            return r;
        if (!(d->path = strdup(path)))
            return -ENOMEM;
        if ((r = sd_bus_message_enter_container(m, 'a', "{sa{sv}}")) < 0)
            return r;
        while ((r = sd_bus_message_enter_container(m, 'e', "sa{sv}")) > 0) {
            if ((r = sd_bus_message_read(m, "s", &interface)) < 0)
                return r;
            const int KNOWN = !strcmp(interface, BLOCK) || !strcmp(interface, FILES) || !strcmp(interface, DRIVE);
            if (!strcmp(interface, FILES))
                d->files = 1;
            if (!KNOWN)
                r = sd_bus_message_skip(m, "a{sv}");
            else if ((r = sd_bus_message_enter_container(m, 'a', "{sv}")) >= 0) {
                while ((r = sd_bus_message_enter_container(m, 'e', "sv")) > 0)
                    if ((r = property(m, d)) < 0 || (r = sd_bus_message_exit_container(m)) < 0)
                        return r;
                if (r >= 0)
                    r = sd_bus_message_exit_container(m);
            }
            if (r < 0 || (r = sd_bus_message_exit_container(m)) < 0)
                return r;
        }
        if (r < 0 || (r = sd_bus_message_exit_container(m)) < 0 || (r = sd_bus_message_exit_container(m)) < 0)
            return r;
    }
    return r < 0 ? r : sd_bus_message_exit_container(m);
}
static int ask(sd_bus *bus, struct disk **out) {
    sd_bus_error    error = SD_BUS_ERROR_NULL;
    sd_bus_message *m     = NULL;
    int             r     = sd_bus_call_method(bus, UDISKS, "/org/freedesktop/UDisks2", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", &error, &m, "");
    if (r >= 0)
        r = read_all(m, out);
    else
        fprintf(stderr, "drives: %s\n", error.message ? error.message : strerror(-r));
    sd_bus_message_unref(m);
    sd_bus_error_free(&error);
    return r;
}

static int begins(const char *text, const char *with) { return text && !strncmp(text, with, strlen(with)); }
// The disks of the computer itself are its own business, unless someone has mounted one where the others are. So is the disk that
// dynOS was started from without being installed (iso_label in profiledef.sh).
static int for_people(const struct disk *d) {
    if (!d->files || d->hidden || !d->usage || strcmp(d->usage, "filesystem") || begins(d->label, "DYNOS_"))
        return 0;
    return !d->own || begins(d->mount, "/run/media/") || begins(d->mount, "/media/") || begins(d->mount, "/mnt/");
}

static void quoted(FILE *out, const char *text) {
    fputc('"', out);
    for (const unsigned char *c = (const unsigned char *)text; *c; ++c) {
        if (*c == '"' || *c == '\\')
            fputc('\\', out);
        if (*c < 32)
            fprintf(out, "\\u%04x", *c);
        else
            fputc(*c, out);
    }
    fputc('"', out);
}
static void title(FILE *out, const struct disk *d) {   // as Vault calls them
    char        text[48];
    const char *name = d->name ? d->name : d->label;
    if (!name) {
        const double GB = (double)d->size / 1e9;
        snprintf(text, sizeof text, GB >= 1 ? "%.*f GB Disk" : "%.*f MB Disk", GB >= 1 && GB < 10 ? 1 : 0, GB >= 1 ? GB : GB * 1000);
        name = text;
    }
    quoted(out, name);
}
static void tell(void) {
    const char *dir = getenv("XDG_RUNTIME_DIR");
    char        path[512], fresh[520];
    int         many = 0;
    if (!dir || snprintf(path, sizeof path, "%s/dynos-drives.json", dir) >= (int)sizeof path)
        return;
    snprintf(fresh, sizeof fresh, "%s.new", path);
    FILE *out = fopen(fresh, "w");
    if (!out)
        return;
    fputc('[', out);
    for (struct disk *d = disks; d; d = d->next) {
        if (!d->mount || !for_people(d))
            continue;
        const struct disk *drive = find(disks, d->drive);
        const char        *kind  = !drive ? "disk" : drive->disc ? "disc" : drive->link && !strcmp(drive->link, "usb") ? "usb" : drive->link && !strcmp(drive->link, "sdio") ? "card" : "disk";
        fputs(many++ ? ",\n{\"id\":" : "{\"id\":", out);
        quoted(out, d->path);
        fputs(",\"name\":", out);
        title(out, d);
        fputs(",\"path\":", out);
        quoted(out, d->mount);
        fprintf(out, ",\"kind\":\"%s\"}", kind);
    }
    fputs("]\n", out);
    if (fclose(out) || rename(fresh, path))
        remove(fresh);
}

static void pulled(const struct disk *d) {
    sd_bus     *user = NULL;
    const char *name = d->name ? d->name : d->label ? d->label : "The disk";
    char        text[400];
    snprintf(text, sizeof text, "Eject “%.120s” before you unplug it or turn it off. What was being written to it may be lost.", name);
    if (sd_bus_open_user(&user) >= 0)
        sd_bus_call_method(user, "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify", NULL, NULL, "susssasa{sv}i",
                           "Vault", 0u, "drive-removable-media", "Disk Not Ejected Properly", text, 0, 0, -1);
    sd_bus_flush_close_unref(user);
}
static int mounted(sd_bus_message *m, void *data, sd_bus_error *error) {
    const sd_bus_error *wrong = sd_bus_message_get_error(m);
    if (wrong && !strstr(wrong->name, "AlreadyMounted"))
        fprintf(stderr, "drives: %s\n", wrong->message);
    stale = 1;
    return 0;
}

static void look(sd_bus *bus) {
    struct disk *now = NULL;
    stale            = 0;
    if (ask(bus, &now) < 0) {
        drop(now);
        tell();                                        // the desktop watches this file, so there has to be one
        return;
    }
    for (struct disk *d = now; d; d = d->next) {
        struct disk *was = find(disks, d->path);
        d->left          = was && was->left && !d->mount;
        // Only when it comes: whoever unmounts one does not want it back.
        if (!was && !d->mount && d->asks && for_people(d))
            sd_bus_call_method_async(bus, NULL, UDISKS, d->path, FILES, "Mount", mounted, NULL, "a{sv}", 0);
    }
    for (struct disk *was = disks; was; was = was->next)
        if (was->mount && !was->left && for_people(was) && !find(now, was->path))
            pulled(was);
    drop(disks);
    disks = now;
    tell();
}

static int changed(sd_bus_message *m, void *data, sd_bus_error *error) {
    const char *path = sd_bus_message_get_path(m), *word;
    if (begins(path, "/org/freedesktop/UDisks2/jobs"))
        return 0;
    if (sd_bus_message_is_signal(m, "org.freedesktop.DBus.Properties", "PropertiesChanged")) {
        struct disk *d = find(disks, path);
        if (d && sd_bus_message_read(m, "s", &word) >= 0 && !strcmp(word, FILES))
            d->left = 1;                               // until the next look says that it is mounted
    } else if (sd_bus_message_read(m, "o", &word) >= 0 && begins(word, "/org/freedesktop/UDisks2/jobs"))
        return 0;                                      // UDisks2 has one of these for all that it does
    stale = 1;
    return 0;
}

static int eject(sd_bus *bus, const char *path) {
    sd_bus_error error = SD_BUS_ERROR_NULL;
    int          r     = ask(bus, &disks);
    if (r < 0)
        return r;
    const struct disk *one = find(disks, path), *drive = one ? find(disks, one->drive) : NULL;
    if (!one)
        return -ENOENT;
    for (const struct disk *d = disks; d && r >= 0; d = d->next)
        if (d->files && d->mount && (d == one || (drive && d->drive && !strcmp(d->drive, drive->path))))
            r = sd_bus_call_method(bus, UDISKS, d->path, FILES, "Unmount", &error, NULL, "a{sv}", 0);
    if (r >= 0 && drive && (drive->ejects || drive->stops))
        r = sd_bus_call_method(bus, UDISKS, drive->path, DRIVE, drive->ejects ? "Eject" : "PowerOff", &error, NULL, "a{sv}", 0);
    if (r < 0)
        fprintf(stderr, "drives: %s\n", error.message ? error.message : strerror(-r));
    sd_bus_error_free(&error);
    return r;
}

int main(int count, char **words) {
    sd_bus *bus = NULL;
    int     r   = sd_bus_open_system(&bus);
    if (r >= 0 && count == 3 && !strcmp(words[1], "eject")) {
        r = eject(bus, words[2]);
        sd_bus_flush_close_unref(bus);
        return r < 0;
    }
    if (r >= 0)
        r = sd_bus_match_signal(bus, NULL, UDISKS, NULL, NULL, NULL, changed, NULL);
    while (r >= 0) {
        r = sd_bus_process(bus, NULL);
        if (r)
            continue;
        if (stale)
            look(bus);
        else
            r = sd_bus_wait(bus, UINT64_MAX);
    }
    fprintf(stderr, "drives: %s\n", strerror(-r));
    sd_bus_unref(bus);
    return 1;
}
