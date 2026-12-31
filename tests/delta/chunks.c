/* Cuts a stream where its content says so, not its place: what two images share gets the same pieces, wherever it lies.
   chunks < IMAGE > LIST     a line for each piece: place, length, two sums. The whole image is checked with SHA-256 afterwards. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { MIN = 16384, MAX = 262144, BUF = 1 << 22 };
int main(void) {
    static uint8_t in[BUF]; uint64_t gear[256], s = 0x9E3779B97F4A7C15ull, at = 0, start = 0, h = 0, a = 14695981039346656037ull, b = 0;
    for (int i = 0; i < 256; ++i) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; gear[i] = s * 0x2545F4914F6CDD1Dull; }
    size_t n;
    while ((n = fread(in, 1, BUF, stdin)))
        for (size_t i = 0; i < n; ++i, ++at) {
            uint8_t c = in[i];
            h = (h << 1) + gear[c]; a = (a ^ c) * 1099511628211ull; b = b * 0x5851F42D4C957F2Dull + c + 0x14057B7EF767814Full;
            uint64_t len = at + 1 - start;
            if ((len >= MIN && !(h >> 48 & 0x7FFF)) || len == MAX) { printf("%llu %llu %016llx%016llx\n", (unsigned long long)start, (unsigned long long)len, (unsigned long long)a, (unsigned long long)b); start = at + 1; h = 0; a = 14695981039346656037ull; b = 0; }
        }
    if (at > start) printf("%llu %llu %016llx%016llx\n", (unsigned long long)start, (unsigned long long)(at - start), (unsigned long long)a, (unsigned long long)b);
}
