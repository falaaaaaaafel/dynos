// A driver may read the picture of a page in pieces of any length again. Since CUPS 2.4.21 libcups gives out one whole line at a
// time and answers 0 to every other request (OpenPrinting/cups issue 1857). Gutenprint asks for parts of a line, Epson's driver
// and the one for receipts for many lines at once: they printed black or empty pages. Drivers of the makers cannot be repaired
// at all. So this stands between the drivers and libcups; cupsd puts it there (SetEnv in cups-files.conf).
#define _GNU_SOURCE
#include <cups/raster.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

typedef struct Page { struct Page *next; cups_raster_t *from; unsigned char *line; unsigned size, given; } Page;       // a line of the page, and how much of it was given
static Page *pages;

#define REAL(name) static __typeof__(name) *real; if (!real) real = (__typeof__(name) *)dlsym(RTLD_NEXT, #name)

static Page *find(cups_raster_t *r) { Page *p = pages; while (p && p->from != r) p = p->next; return p; }

static void begin(cups_raster_t *r, unsigned size) {
    Page *p = find(r);
    if (!p) { if (!(p = calloc(1, sizeof *p))) return; p->from = r; p->next = pages; pages = p; }
    free(p->line); p->line = size ? malloc(size) : NULL; p->size = p->given = p->line ? size : 0;
}

unsigned cupsRasterReadHeader(cups_raster_t *r, cups_page_header_t *h) {
    REAL(cupsRasterReadHeader); unsigned good = real(r, h);
    if (good) begin(r, h->cupsBytesPerLine);
    return good;
}

unsigned cupsRasterReadHeader2(cups_raster_t *r, cups_page_header2_t *h) {
    REAL(cupsRasterReadHeader2); unsigned good = real(r, h);
    if (good) begin(r, h->cupsBytesPerLine);
    return good;
}

unsigned cupsRasterReadPixels(cups_raster_t *r, unsigned char *to, unsigned size) {
    REAL(cupsRasterReadPixels); Page *p = find(r); unsigned done = 0, n;
    if (!p || !p->size) return real(r, to, size);
    for (; done < size; done += n) {
        if (p->given == p->size && size - done >= p->size) {
            if (!(n = real(r, to + done, p->size))) break;
        } else {
            if (p->given == p->size) { if (!real(r, p->line, p->size)) break; p->given = 0; }
            n = p->size - p->given; if (n > size - done) n = size - done;
            memcpy(to + done, p->line + p->given, n); p->given += n;
        }
    }
    return done;
}

void cupsRasterClose(cups_raster_t *r) {
    REAL(cupsRasterClose);
    for (Page **p = &pages; *p; p = &(*p)->next)
        if ((*p)->from == r) { Page *x = *p; *p = x->next; free(x->line); free(x); break; }
    real(r);
}
