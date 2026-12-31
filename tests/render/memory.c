// Memory as apps use it. ballast MB: holds so much that cannot be swapped out. apps MB: fills it with what compresses about three to
// one, as the memory of apps does, waits for SIGUSR1, reads all of it once and says how long that took. front MB: reads all of it ten
// times in a second, as the app in front, and says at SIGTERM how long the slowest hundredth took.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t said, ended;
static void   on(int n) { *(n == SIGUSR1 ? &said : &ended) = 1; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static int    order(const void* a, const void* b) { double x = *(const double*)a, y = *(const double*)b; return (x > y) - (x < y); }

int main(int n, char** a) {
    const size_t size = strtoull(a[2], 0, 10) << 20, page = 4096;
    char*        m = mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    unsigned     seed = 7;
    if (m == MAP_FAILED) return perror("mmap"), 1;
    madvise(m, size, MADV_NOHUGEPAGE);
    for (size_t p = 0; p < size; p += page)
        for (size_t i = 0; i < page; i += 4) *(unsigned*)(m + p + i) = i < page / 4 ? (seed = seed * 1664525u + 1013904223u) : (unsigned)(p >> 20);
    struct sigaction s = {.sa_handler = on};
    sigaction(SIGUSR1, &s, 0), sigaction(SIGTERM, &s, 0);
    if (*a[1] == 'b') { if (mlock(m, size)) return perror("mlock"), 1; puts("ready"), fflush(stdout); while (!ended) pause(); return 0; }
    puts("ready"), fflush(stdout);
    volatile unsigned long sum = 0;
    if (*a[1] == 'a') {
        while (!said) pause();
        const double t = now();
        for (size_t p = 0; p < size; p += page) sum += m[p];
        printf("all of it read again in %.0f ms\n", now() - t);
        return 0;
    }
    static double took[1 << 16];
    int           k = 0;
    while (!ended && k < 1 << 16) {
        const double t = now();
        for (size_t p = 0; p < size; p += page) sum += m[p];
        took[k++] = now() - t;
        usleep(100000);
    }
    qsort(took, k, sizeof *took, order);
    printf("one look at it: middle %.0f ms, 99 of 100 within %.0f ms, longest %.0f ms (%d)\n", took[k / 2], took[k * 99 / 100], took[k - 1], k);
}
