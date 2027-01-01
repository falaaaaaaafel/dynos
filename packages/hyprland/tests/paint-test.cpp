// wallpaper-paint with a picture of two dots, red and blue: does each way of filling put them where they belong?
//   paint-test ./wallpaper-paint
#include <cstdint>
#include <cstdio>
#include <string>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include <cairo/cairo.h>

static std::string        painter;
static int                wrong = 0;

static std::vector<uint32_t> paint(int w, int h, const char* fill, const char* colour, const char* dim, const char* path, int& code) {
    const int  MEMORY = memfd_create("test", 0);
    const auto SIZE   = size_t(w) * h * 4;
    if (ftruncate(MEMORY, SIZE))
        return {};
    const auto PID = fork();
    if (!PID) {
        dup2(MEMORY, 0);
        if (!freopen("/dev/null", "w", stderr))
            _exit(1);
        execl(painter.c_str(), "wallpaper-paint", std::to_string(w).c_str(), std::to_string(h).c_str(), "1", fill, colour, dim, path, nullptr);
        _exit(127);
    }
    int end = 0;
    waitpid(PID, &end, 0);
    code      = WIFEXITED(end) ? WEXITSTATUS(end) : -1;
    auto                  all = static_cast<uint32_t*>(mmap(nullptr, SIZE, PROT_READ, MAP_SHARED, MEMORY, 0));
    std::vector<uint32_t> dots(all, all + size_t(w) * h);
    for (auto& d : dots)
        d &= 0xffffff;
    munmap(all, SIZE);
    close(MEMORY);
    return dots;
}

static void check(const char* what, bool right) {
    std::printf("%s: %s\n", right ? "ok" : "WRONG", what);
    wrong += !right;
}

int main(int, char** words) {
    painter = words[1];
    constexpr uint32_t RED = 0xff0000, BLUE = 0x0000ff, GROUND = 0x102030;
    const char*        PICTURE = "paint-test.png";
    auto               s       = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 2, 1);
    auto               d       = reinterpret_cast<uint32_t*>(cairo_image_surface_get_data(s));
    d[0] = RED; d[1] = BLUE;
    cairo_surface_mark_dirty(s);
    cairo_surface_write_to_png(s, PICTURE);
    int  code = 0;
    auto a    = paint(8, 8, "stretch", "#102030", "0", PICTURE, code);
    check("stretched over all of it", !code && a[0] == RED && a[7] == BLUE && a[63] == BLUE && a[56] == RED);
    a = paint(8, 8, "fill", "#102030", "0", PICTURE, code);
    check("filled: nothing of the ground is left, and the middle of the picture is in the middle", !code && (a[0] >> 16) > 0xe0 && (a[63] & 0xff) > 0xe0 && !(a[0] & 0xff00));
    a = paint(8, 8, "fit", "#102030", "0", PICTURE, code);
    check("fitted: the ground above and below", !code && a[0] == GROUND && a[63] == GROUND && a[3 * 8] == RED && a[3 * 8 + 7] == BLUE);
    a = paint(8, 8, "center", "#102030", "0", PICTURE, code);
    check("in the middle, dot for dot", !code && a[0] == GROUND && a[4 * 8 + 3] == RED && a[4 * 8 + 4] == BLUE && a[4 * 8 + 5] == GROUND);
    a = paint(8, 8, "tile", "#102030", "0", PICTURE, code);
    check("tiled", !code && a[0] == RED && a[1] == BLUE && a[2] == RED && a[63] == BLUE);
    a = paint(4, 4, "fill", "#102030", "0.5", "", code);
    check("no picture: the colour, half as bright", !code && ((a[0] >> 16) + 1) / 2 == 4 && (a[0] & 0xff) == 0x18);
    a = paint(4, 4, "fill", "#102030", "0", "/nowhere.jpg", code);
    check("a picture that is not there is said so", code == 4);
    unlink(PICTURE);
    return wrong;
}
