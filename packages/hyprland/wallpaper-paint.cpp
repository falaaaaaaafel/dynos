// Paints a wallpaper into the shared memory on descriptor 0 (XRGB, WIDTH x HEIGHT) and ends.
//   wallpaper-paint WIDTH HEIGHT SCALE FILL COLOUR DIM PATH
// FILL: fill, fit, stretch, center (one dot of the picture is one of the screen), tile.   DIM: 0 to 1, black over it.
//   wallpaper-paint WIDTH HEIGHT FILE      the other way round: what lies in the memory becomes a JPEG, for the lock screen: as much darker
// as the white letters on it need. FILE is the one from before or the new one, never half of it.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <jpeglib.h>
#include <hyprgraphics/image/Image.hpp>

// How light the picture is where the lock screen writes: the day and the time above, the name and the password below.
static double lightBelowLetters(const unsigned char* dots, const int W, const int H) {
    const auto PART = [&](double x1, double y1, double x2, double y2) {
        double sum = 0;
        int    n   = 0;
        for (int y = y1 * H; y < y2 * H; y += 4)
            for (int x = x1 * W; x < x2 * W; x += 4, ++n) {
                const auto* DOT = dots + (size_t(y) * W + x) * 4;
                sum += 0.0722 * DOT[0] + 0.7152 * DOT[1] + 0.2126 * DOT[2];
            }
        return n ? sum / n / 255 : 0;
    };
    return std::max(PART(0.3, 0.05, 0.7, 0.3), PART(0.35, 0.55, 0.65, 0.8));
}

static int keep(const int W, const int H, const std::string& file) {
    const auto DOTS = mmap(nullptr, size_t(W) * H * 4, PROT_READ, MAP_SHARED, 0, 0);
    if (DOTS == MAP_FAILED)
        return 3;
    const double  PART = std::clamp(0.58 / std::max(lightBelowLetters(static_cast<unsigned char*>(DOTS), W, H), 0.01), 0.6, 0.94);
    unsigned char darker[256];
    for (int i = 0; i < 256; ++i)
        darker[i] = std::lround(i * PART);
    std::string row(size_t(W) * 4, 0);

    const auto NEXT = file + "." + std::to_string(getpid());
    const auto OUT  = std::fopen(NEXT.c_str(), "wb");
    if (!OUT)
        return 6;
    jpeg_compress_struct c; // what cannot be written ends the program (jpeg_std_error), and the file from before stays
    jpeg_error_mgr       errors;
    c.err = jpeg_std_error(&errors);
    jpeg_create_compress(&c);
    jpeg_stdio_dest(&c, OUT);
    c.image_width = W, c.image_height = H, c.input_components = 4, c.in_color_space = JCS_EXT_BGRX;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, 95, TRUE);
    c.comp_info[0].h_samp_factor = c.comp_info[0].v_samp_factor = 1; // colours as fine as light
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < c.image_height) {
        const auto* FROM = static_cast<unsigned char*>(DOTS) + size_t(c.next_scanline) * W * 4;
        std::transform(FROM, FROM + row.size(), row.begin(), [&](unsigned char v) { return darker[v]; });
        auto LINE = reinterpret_cast<JSAMPROW>(row.data());
        jpeg_write_scanlines(&c, &LINE, 1);
    }
    jpeg_finish_compress(&c);
    const bool WHOLE = !std::ferror(OUT);
    if (std::fclose(OUT) || !WHOLE || std::rename(NEXT.c_str(), file.c_str())) {
        unlink(NEXT.c_str());
        return 6;
    }
    return 0;
}

int main(int count, char** words) {
    if (count == 4)
        return keep(std::atoi(words[1]), std::atoi(words[2]), words[3]);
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
