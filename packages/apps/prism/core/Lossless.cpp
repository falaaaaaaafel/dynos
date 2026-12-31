#include "Lossless.hpp"
#include "Exif.hpp"

#include <QScopeGuard>
#include <cmath>
#include <turbojpeg.h>

namespace {
    struct Told { QSize size, block; };                        // block: what a crop has to begin at
    Told look(tjhandle h, const QByteArray& b) {
        if (!h || tj3DecompressHeader(h, reinterpret_cast<const unsigned char*>(b.constData()), size_t(b.size())) != 0) return {};
        const int sub = tj3Get(h, TJPARAM_SUBSAMP);
        if (sub < 0 || sub >= TJ_NUMSAMP) return {};
        return {{tj3Get(h, TJPARAM_JPEGWIDTH), tj3Get(h, TJPARAM_JPEGHEIGHT)}, {tjMCUWidth[sub], tjMCUHeight[sub]}};
    }
    bool jpeg(const QByteArray& b) { return b.startsWith("\xff\xd8\xff"); }
}

QTransform Lossless::turning(int o, const QSize& s) {
    const double w = s.width(), h = s.height();
    switch (o) {
        case 2: return {-1, 0, 0, 1, w, 0};
        case 3: return {-1, 0, 0, -1, w, h};
        case 4: return {1, 0, 0, -1, 0, h};
        case 5: return {0, 1, 1, 0, 0, 0};
        case 6: return {0, 1, -1, 0, h, 0};
        case 7: return {0, -1, -1, 0, h, w};
        case 8: return {0, -1, 1, 0, 0, w};
        default: return {};
    }
}
int Lossless::orientation(const QTransform& t) {
    for (int o = 1; o <= 8; ++o)
        if (const auto a = turning(o, {2, 1}); a.m11() == t.m11() && a.m12() == t.m12() && a.m21() == t.m21() && a.m22() == t.m22()) return o;
    return 0;
}

std::optional<Lossless::Way> Lossless::way(const Recipe& recipe, const QSize& stored, int orientation) {
    Way    now{turning(orientation, stored), QRect(QPoint(), stored), stored};
    QSizeF size = now.turn.mapRect(QRectF(QPointF(), stored)).size();
    for (const auto& s : recipe.steps) {
        if (s.what == "turn" || s.what == "mirror") now.turn *= Recipe::way(size, s);
        else if (s.what == "take") {
            const auto t = Recipe::way(size, s);
            const auto near = [](double a, double b) { return std::abs(a - b) < 1e-3; };
            if (!t.isAffine() || !near(t.m11(), 1) || !near(t.m22(), 1) || !near(t.m12(), 0) || !near(t.m21(), 0) || !near(t.dx(), std::round(t.dx())) || !near(t.dy(), std::round(t.dy()))) return {};
            const QRect part(QPoint(-int(std::lround(t.dx())), -int(std::lround(t.dy()))), Recipe::size(size, s).toSize());
            now.kept = now.turn.inverted().mapRect(QRectF(part)).toRect() & now.kept;
            now.turn *= QTransform::fromTranslate(-part.x(), -part.y());
            if (now.kept.size() != (std::abs(now.turn.m12()) > 0.5 ? part.size().transposed() : part.size())) return {}; // it reaches past the edge
        } else return {};
        size = Recipe::size(size, s);
    }
    return now;
}

QByteArray Lossless::saved(const QByteArray& b, const Recipe& recipe, bool place, bool all) {
    if (!jpeg(b))
        return {};
    const auto h    = tj3Init(TJINIT_TRANSFORM);
    const auto end  = qScopeGuard([&] { tj3Destroy(h); });
    const auto told = look(h, b);
    if (told.size.isEmpty()) return {};
    const auto before = Exif::read(b);
    const auto to     = way(recipe, told.size, before.orientation);
    if (!to || to->kept.x() % told.block.width() || to->kept.y() % told.block.height()) return {};
    auto out = b;
    if (to->kept.size() != told.size) {
        tjtransform t{};
        t.r       = {to->kept.x(), to->kept.y(), to->kept.width(), to->kept.height()};
        t.op      = TJXOP_NONE;
        t.options = TJXOPT_CROP | (told.size.width() * qint64(told.size.height()) < 30'000'000 ? TJXOPT_OPTIMIZE : 0);
        unsigned char* made = nullptr;
        size_t         size = 0;
        const auto     free = qScopeGuard([&] { tj3Free(made); });
        if (tj3Transform(h, reinterpret_cast<const unsigned char*>(b.constData()), size_t(b.size()), 1, &made, &size, &t) != 0 || !made) return {};
        out = QByteArray(reinterpret_cast<const char*>(made), qsizetype(size));
    }
    return Exif::held(out, orientation(to->turn), to->kept.width(), to->kept.height(), place, all);
}

QRect Lossless::nearest(const QByteArray& b, const Recipe& before, const QRect& crop) {
    if (!jpeg(b))
        return crop;
    const auto h    = tj3Init(TJINIT_TRANSFORM);
    const auto end  = qScopeGuard([&] { tj3Destroy(h); });
    const auto told = look(h, b);
    if (told.size.isEmpty()) return crop;
    const auto to = way(before, told.size, Exif::read(b).orientation);
    if (!to) return crop;
    // In the pixels as they are stored it moves to where a block begins, but not past the other edge.
    auto       r    = to->turn.inverted().mapRect(QRectF(crop)).toRect();
    const auto step = [](int at, int size, int from, int whole, int block) {
        int best = int(std::lround(double(at) / block)) * block;
        while (best + size > from + whole) best -= block;
        while (best < from) best += block;
        return best + size <= from + whole ? best : at;
    };
    r.moveTo(step(r.x(), r.width(), to->kept.x(), to->kept.width(), told.block.width()), step(r.y(), r.height(), to->kept.y(), to->kept.height(), told.block.height()));
    return to->turn.mapRect(QRectF(r)).toRect();
}
