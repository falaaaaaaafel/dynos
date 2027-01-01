// Paints a wallpaper into the shared memory on descriptor 0 (XRGB, WIDTH x HEIGHT) and ends.
//   wallpaper-paint WIDTH HEIGHT SCALE FILL COLOUR DIM PATH
// FILL: fill, fit, stretch, center (one dot of the picture is one of the screen), tile.   DIM: 0 to 1, black over it.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/mman.h>
#include <hyprgraphics/image/Image.hpp>

int main(int count, char** words) {
    if (count != 8)
        return 2;
    const int         W = std::atoi(words[1]), H = std::atoi(words[2]);
    const std::string FILL = words[4], PATH = words[7];
    const double      DIM = std::clamp(std::atof(words[6]), 0.0, 1.0);
    unsigned          red = 16, green = 16, blue = 20;
    std::sscanf(words[5], "#%2x%2x%2x", &red, &green, &blue);

    void* memory = mmap(nullptr, size_t(W) * H * 4, PROT_READ | PROT_WRITE, MAP_SHARED, 0, 0);
    if (memory == MAP_FAILED)
        return 3;
    auto to = cairo_image_surface_create_for_data(static_cast<unsigned char*>(memory), CAIRO_FORMAT_RGB24, W, H, W * 4);
    auto c  = cairo_create(to);
    cairo_set_source_rgb(c, red / 255.0, green / 255.0, blue / 255.0);
    cairo_paint(c);

    if (!PATH.empty()) {
        Hyprgraphics::CImage image(PATH, {double(W), double(H)}); // the size is for drawings (SVG)
        if (!image.success()) {
            std::fprintf(stderr, "wallpaper: %s: %s\n", PATH.c_str(), image.getError().c_str());
            return 4;
        }
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
        const auto SURFACE = image.cairoSurface();
#pragma GCC diagnostic pop
        const double w = SURFACE->size().x, h = SURFACE->size().y;
        if (w < 1 || h < 1)
            return 4;
        double x = W / w, y = H / h; // how much larger it gets
        if (FILL == "fit")
            x = y = std::min(x, y);
        else if (FILL == "center" || FILL == "tile")
            x = y = 1;
        else if (FILL != "stretch")
            x = y = std::max(x, y);
        auto from = cairo_pattern_create_for_surface(SURFACE->cairo());
        cairo_pattern_set_filter(from, x == 1 && y == 1 ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_GOOD); // GOOD takes in every dot when it gets smaller
        cairo_pattern_set_extend(from, FILL == "tile" ? CAIRO_EXTEND_REPEAT : CAIRO_EXTEND_PAD);
        cairo_save(c);
        if (FILL != "tile")
            cairo_translate(c, std::round((W - w * x) / 2), std::round((H - h * y) / 2));
        cairo_scale(c, x, y);
        cairo_set_source(c, from);
        if (FILL == "tile")
            cairo_paint(c);
        else {
            cairo_rectangle(c, 0, 0, w, h);
            cairo_fill(c);
        }
        cairo_restore(c);
        cairo_pattern_destroy(from);
    }
    if (DIM > 0) {
        cairo_set_source_rgba(c, 0, 0, 0, DIM);
        cairo_paint(c);
    }
    cairo_surface_flush(to);
    return cairo_status(c) == CAIRO_STATUS_SUCCESS ? 0 : 5;
}
