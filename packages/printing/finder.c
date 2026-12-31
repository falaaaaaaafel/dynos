// Finds printers in the network, and does nothing else. It sleeps until Avahi, which listens for the whole system anyway,
// hears of one, writes the list to a file, and sleeps again. It has no rights: a systemd path unit sees the file change
// and starts the program that sets the printers up. One line for each printer:
//   service <tab> name <tab> host <tab> port <tab> "here" or "gone" <tab> TXT record, one <tab> between two entries
// A printer that is gone stays in the list for ten minutes: most of them only sleep, or the Wi-Fi was away for a moment.
#define _GNU_SOURCE
#include <avahi-client/client.h>
#include <avahi-client/lookup.h>
#include <avahi-common/error.h>
#include <avahi-common/malloc.h>
#include <avahi-common/simple-watch.h>
#include <avahi-common/timeval.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { GONE = 600, MOST = 200, TEXT = 1300 };
static const char *types[] = {"_ipps._tcp", "_ipp._tcp", "_pdl-datastream._tcp", "_printer._tcp"};
typedef struct Printer { struct Printer *next; char *type, *name, *host, *text; int port, seen; long gone; } Printer;

static AvahiSimplePoll *poll_;
static AvahiClient *client;
static AvahiServiceBrowser *browsers[4];
static AvahiTimeout *writing, *waiting;
static Printer *printers;
static const char *file;

static long now(void) { struct timespec t; clock_gettime(CLOCK_BOOTTIME, &t); return t.tv_sec; }

static void in(AvahiTimeout **timer, unsigned ms, AvahiTimeoutCallback call) {
    const AvahiPoll *api = avahi_simple_poll_get(poll_); struct timeval t;
    avahi_elapse_time(&t, ms, 0);
    if (*timer) api->timeout_update(*timer, &t); else *timer = api->timeout_new(api, &t, call, NULL);
}

static void put(FILE *f, const char *s) { for (; *s; s++) fputc((unsigned char)*s < 32 || *s == 127 ? ' ' : *s, f); }

static void write_list(AvahiTimeout *t, void *u) {
    (void)u; avahi_simple_poll_get(poll_)->timeout_free(t); if (t == waiting) waiting = NULL; else writing = NULL;
    char fresh[4096]; snprintf(fresh, sizeof fresh, "%s.new", file);
    FILE *f = fopen(fresh, "w"); if (!f) { perror(fresh); return; }
    long next = 0, n = now(); int count = 0;
    for (Printer **p = &printers; *p;) {
        Printer *x = *p;
        if (x->gone && n - x->gone >= GONE) { *p = x->next; free(x->type); free(x->name); free(x->host); free(x->text); free(x); continue; }
        if (x->gone && (!next || x->gone + GONE < next)) next = x->gone + GONE;
        if (x->host && count++ < MOST) {
            fprintf(f, "%s\t", x->type); put(f, x->name); fputc('\t', f); put(f, x->host);
            fprintf(f, "\t%d\t%s", x->port, x->gone ? "gone" : "here"); fprintf(f, "%s\n", x->text ? x->text : "");
        }
        p = &x->next;
    }
    if (fclose(f) || rename(fresh, file)) perror(file);
    if (next) in(&waiting, (unsigned)(next - n + 1) * 1000, write_list);
}
static void later(void) { in(&writing, 1200, write_list); }

static Printer *find(const char *type, const char *name) {
    for (Printer *p = printers; p; p = p->next) if (!strcmp(p->type, type) && !strcmp(p->name, name)) return p;
    return NULL;
}

static void resolved(AvahiServiceResolver *r, AvahiIfIndex i, AvahiProtocol p, AvahiResolverEvent event, const char *name, const char *type,
                     const char *domain, const char *host, const AvahiAddress *a, uint16_t port, AvahiStringList *txt, AvahiLookupResultFlags f, void *u) {
    (void)i; (void)p; (void)domain; (void)a; (void)f; (void)u;
    Printer *x = event == AVAHI_RESOLVER_FOUND ? find(type, name) : NULL;
    if (x) {
        char *text = malloc(TEXT + 8); size_t n = 0;                       // the TXT record, without what would break the list
        for (; txt; txt = avahi_string_list_get_next(txt)) {
            const uint8_t *t = avahi_string_list_get_text(txt); size_t l = avahi_string_list_get_size(txt);
            if (n + l + 2 > TEXT) break;
            text[n++] = '\t'; for (size_t k = 0; k < l; k++) text[n++] = t[k] < 32 || t[k] == 127 ? ' ' : (char)t[k];
        }
        text[n] = 0;
        if (!x->host || strcmp(x->host, host) || x->port != port || strcmp(x->text ? x->text : "", text) || x->gone) {
            free(x->host); free(x->text); x->host = strdup(host); x->text = text; x->port = port; x->gone = 0; later();
        } else free(text);
    }
    avahi_service_resolver_free(r);
}

static void browsed(AvahiServiceBrowser *b, AvahiIfIndex i, AvahiProtocol p, AvahiBrowserEvent event, const char *name, const char *type,
                    const char *domain, AvahiLookupResultFlags f, void *u) {
    (void)b; (void)f; (void)u;
    if (event == AVAHI_BROWSER_NEW) {
        Printer *x = find(type, name);
        if (!x) { x = calloc(1, sizeof *x); x->type = strdup(type); x->name = strdup(name); x->next = printers; printers = x; }
        x->seen++;                                                         // once for each interface and each kind of address
        avahi_service_resolver_new(client, i, p, name, type, domain, AVAHI_PROTO_UNSPEC, 0, resolved, NULL);
    } else if (event == AVAHI_BROWSER_REMOVE) {
        Printer *x = find(type, name);
        if (x && x->seen > 0 && !--x->seen) { x->gone = now(); later(); }
    }
}

static void state(AvahiClient *c, AvahiClientState s, void *u) {
    (void)u; client = c;
    if (s == AVAHI_CLIENT_S_RUNNING) {
        for (int k = 0; k < 4; k++) if (!browsers[k]) browsers[k] = avahi_service_browser_new(c, AVAHI_IF_UNSPEC, AVAHI_PROTO_UNSPEC, types[k], NULL, 0, browsed, NULL);
    } else if (s == AVAHI_CLIENT_FAILURE) avahi_simple_poll_quit(poll_);   // Avahi went away: systemd starts this again
}

int main(int n, char **a) {
    if (n != 2) { fprintf(stderr, "usage: finder FILE\n"); return 2; }
    file = a[1]; poll_ = avahi_simple_poll_new(); int error = 0;
    if (!poll_ || !avahi_client_new(avahi_simple_poll_get(poll_), AVAHI_CLIENT_NO_FAIL, state, NULL, &error)) { fprintf(stderr, "Avahi: %s\n", avahi_strerror(error)); return 1; }
    avahi_simple_poll_loop(poll_);
    return 1;
}
