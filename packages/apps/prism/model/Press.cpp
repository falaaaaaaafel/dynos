#include "Press.hpp"
#include "core/Develop.hpp"
#include "core/Draw.hpp"

#include <QColorSpace>
#include <QPainter>
#include <QScopeGuard>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {
    int halvesFor(double scale) { int h = 0; while (h < 5 && scale <= std::ldexp(1, -h - 1) * 1.001) ++h; return h; }
}
Press& Press::the() {
    static Press one;
    return one;
}
Press::Press() {
    m_pool.setMaxThreadCount(std::clamp(QThread::idealThreadCount() - 1, 1, 3));
    m_pool.setThreadPriority(QThread::LowPriority);            // the window comes first
    m_pool.setExpiryTimeout(8000);
    m_whole.setMaxCost(440 << 10);                             // one picture of a hundred million pixels, or a dozen of a telephone
    m_parts.setMaxCost(96 << 10);
}
void Press::forget() {
    const QMutexLocker held(&m_lock);
    m_whole.clear();
    m_parts.clear();
}
void Press::rest() {
    const QMutexLocker held(&m_lock);
    for (auto* c : {&m_whole, &m_parts}) {
        const auto most = c->maxCost();
        c->setMaxCost(48 << 10);
        c->setMaxCost(most);
    }
}
QRect Press::pixels(const QRectF& area, double scale) {
    const int x = int(std::floor(area.left() * scale + 1e-6)), y = int(std::floor(area.top() * scale + 1e-6));
    return {QPoint(x, y), QPoint(std::max(x, int(std::ceil(area.right() * scale - 1e-6)) - 1), std::max(y, int(std::ceil(area.bottom() * scale - 1e-6)) - 1))};
}

QImage Press::once(const QByteArray& key, const Stop& stop, const std::function<QImage()>& make) {
    {
        QMutexLocker held(&m_lock);
        for (;;) {
            if (const auto* i = m_whole.object(key)) return *i;
            if (!m_busy.contains(key)) break;
            m_done.wait(&m_lock, 20);
            if (stop && stop()) return {};
        }
        m_busy << key;
    }
    const auto leave = qScopeGuard([&] { const QMutexLocker held(&m_lock); m_busy.remove(key); m_done.wakeAll(); });
    const auto i     = make();
    if (!i.isNull() && !(stop && stop())) {
        const QMutexLocker held(&m_lock);
        m_whole.insert(key, new QImage(i), std::max<qsizetype>(1, i.sizeInBytes() >> 10));
    }
    return i;
}
double Press::finest(const Leaf& leaf) {
    if (!leaf.source || !leaf.picture())
        return 0;
    const QMutexLocker held(&m_lock);
    for (int h = 0; h < 6; ++h)
        if (m_whole.contains(QByteArray::number(leaf.source->serial) + '|' + QByteArray::number(h) + '|')) return std::ldexp(1, -h);
    return 0;
}

void Press::ready(const Leaf& leaf, double scale) {
    if (!leaf.picture() || leaf.source->info.size.isEmpty() || leaf.source->info.vector) return;
    const auto&  s    = *leaf.source;
    const double dots = double(s.info.size.width()) * s.info.size.height();
    if (dots > 110e6) return;                                  // it would take the memory of all others
    if (scale < 1) { original(s, halvesFor(scale), false, {}); return; }
    const auto all = original(s, 0, false, {});
    if (dots > 40e6 && !all.isNull())                          // a quarter as well: to go through all of it for each step nearer takes too long
        once(QByteArray::number(s.serial) + "|2|", {}, [&] { return Develop::window(all, QRectF(QPointF(), all.size()), QSize((all.width() + 3) / 4, (all.height() + 3) / 4), false, false, {}); });
}

// `halves`: how often the size is halved. A JPEG is unpacked at that size at once, which takes an eighth of the memory and half the time.
QImage Press::original(const Source& s, int halves, bool deep, const Stop& stop) {
    const auto size = s.info.size;
    const auto from = QByteArray::number(s.serial) + '|';
    if (deep && s.info.depth < 16) deep = false;               // eight bits are all it has
    const auto name = [&](int h) { return from + QByteArray::number(h) + '|' + (deep ? "deep" : ""); };
    {                                                          // a finer one that is there is as good, and sooner had than the file is read again
        const QMutexLocker held(&m_lock);
        for (int h = halves; h >= 0; --h)
            if (const auto* i = m_whole.object(name(h))) return *i;
    }
    const auto full = [&] {
        return once(name(0), stop, [&] {
            const auto i = Picture::read(s.bytes(), s.name, nullptr, 0, {}, deep);
            if (i.isNull()) throw Trouble("The image could not be read.");
            return i;
        });
    };
    if (halves == 0)
        return full();
    const QSize to((size.width() + (1 << halves) - 1) >> halves, (size.height() + (1 << halves) - 1) >> halves);
    return once(name(halves), stop, [&]() -> QImage {
        if (s.info.format == "jpeg" && halves <= 3 && !deep) {
            const auto i = Picture::read(s.bytes(), s.name, nullptr, 0, to);
            if (i.isNull()) throw Trouble("The image could not be read.");
            return i;
        }
        const auto i = full();
        return i.isNull() || (stop && stop()) ? QImage() : Develop::window(i, QRectF(QPointF(), i.size()), to, false, false, stop);
    });
}

namespace { constexpr int STRIP = 512, MORE = STRIP + 128; }   // lines at a time, and with what sharpening needs around them
// For a file: some lines of a large JPEG, of which a third at a time is unpacked. So the whole original and the whole of what becomes of it
// are never there together, which would be eight hundred megabytes for a hundred million dots. Empty: not for this picture, or this part.
QImage Press::third(const Source& s, const QRect& px, const Stop& stop) {
    const auto size = s.info.size;
    if (!s.info.plain || qint64(size.width()) * size.height() < large || px.height() > MORE || !QRect(QPoint(), size).contains(px)) return {};
    const int high = (size.height() + 2) / 3, top = px.top() / high * high, rows = std::min(high + MORE, size.height() - top); // the same ones, from above and from below
    Third now;
    {
        const QMutexLocker held(&m_lock);
        if (m_third.serial == s.serial && m_third.top == top) now = m_third;
        else m_third = {};
    }
    if (now.lines.isNull()) {
        if (stop && stop()) return {};
        now = {s.serial, top, Picture::lines(s.bytes(), QRect(0, top, size.width(), rows))};
        if (now.lines.isNull()) return {};
        const QMutexLocker held(&m_lock);
        m_third = now;
    }
    return Develop::window(now.lines, px.translated(0, -now.top), px.size(), true, false, stop); // with sixteen bits, as from a whole one
}

namespace {
    bool looks(const Step& s) { return s.what == "ground" || s.how.contains("seed") || s.how.value("kind").toString() == "ground"; } // at colours, to find a shape
    // Where the picture is after so many steps that only another one can say: "cut" goes by what it finds.
    qsizetype cutAt(const Recipe& r, qsizetype steps) { for (qsizetype i = steps; i > 0; --i) if (r.steps[i - 1].what == "cut") return i; return 0; }
    std::optional<QPoint> shifted(const Step& s, const QSizeF& was) { // an upright crop in whole pixels: which is its first one
        if (s.what != "take") return {};
        const auto c = s.how["corners"].toList();
        if (c.size() != 8) return {};
        const auto   at = [&](int i) { return QPointF(c[i * 2].toDouble() * was.width(), c[i * 2 + 1].toDouble() * was.height()); };
        const auto   a = at(0), b = at(1), d = at(2), e = at(3);
        const double near = 1e-3;
        const bool   upright = std::abs(a.y() - b.y()) < near && std::abs(b.x() - d.x()) < near && std::abs(d.y() - e.y()) < near && std::abs(e.x() - a.x()) < near;
        const bool   same    = std::abs(d.x() - a.x() - s.how["width"].toInt()) < near && std::abs(d.y() - a.y() - s.how["height"].toInt()) < near;
        const QPoint p       = a.toPoint();
        return upright && same && std::abs(a.x() - p.x()) < near && std::abs(a.y() - p.y()) < near ? std::optional(p) : std::nullopt;
    }
}

// The whole picture after so many steps, for those that need to see all of it.
QImage Press::after(const Leaf& leaf, qsizetype steps, int halves, bool deep, const Stop& stop) {
    if (!steps)
        return original(*leaf.source, halves, deep, stop);
    Recipe r;
    r.steps = leaf.recipe.steps.first(steps);
    if (leaf.source->info.size.width() * qint64(leaf.source->info.size.height()) >> (2 * halves) > 60'000'000) deep = false; // half a gigabyte is enough
    return once(QByteArray::number(leaf.source->serial) + '|' + QByteArray::number(halves) + '|' + (deep ? "deep" : "") + r.key(), stop, [&]() -> QImage {
        const auto&  s = r.steps.last();
        const double f = std::ldexp(1, -halves);
        QImage       in;
        if (steps == 1 || cutAt(r, steps - 1) == steps - 1) in = after(leaf, steps - 1, halves, deep, stop);
        else {
            Leaf before = leaf;
            before.recipe.steps.resize(steps - 1);
            const auto size = sizeAfter(before, steps - 1);
            in = made(leaf, steps - 1, f, pixels(QRectF(QPointF(), size), f), deep, stop);
        }
        if (in.isNull()) return {};
        if (deep && in.depth() < 64) in = in.convertToFormat(in.hasAlphaChannel() ? QImage::Format_RGBA64 : QImage::Format_RGBX64);
        return Recipe::run(in, Recipe::at(s, f), stop);
    });
}
QSizeF Press::sizeAfter(const Leaf& leaf, qsizetype steps) {
    const auto cut = cutAt(leaf.recipe, steps);
    QSizeF     now = leaf.source->info.size;
    if (cut) now = after(leaf, cut, 0, false, {}).size();
    for (qsizetype i = cut; i < steps; ++i) now = Recipe::size(now, leaf.recipe.steps[i]);
    return now;
}

// The pixels `px` of the picture after so many steps, when it has `scale` pixels to each of its own.
QImage Press::made(const Leaf& leaf, qsizetype n, double scale, const QRect& px, bool deep, const Stop& stop) {
    if (stop && stop())
        return {};
    const auto& all   = leaf.recipe.steps;
    const auto  whole = [&](int least) {                       // from a whole picture that is there or has to be
        const int  h = std::min(halvesFor(scale), least);
        const auto i = after(leaf, n, h, deep, stop);
        if (i.isNull()) return i;
        const auto   size = n == leaf.recipe.steps.size() ? leaf.size : sizeAfter(leaf, n);
        const double kx = i.width() / size.width(), ky = i.height() / size.height();
        // At a size that it has already: pixel for pixel.
        if (std::abs(kx - scale) * size.width() < 1.01 && std::abs(ky - scale) * size.height() < 1.01) return Develop::window(i, px, px.size(), deep, false, stop);
        return Develop::window(i, QRectF(px.x() / scale * kx, px.y() / scale * ky, px.width() / scale * kx, px.height() / scale * ky), px.size(), deep, scale >= 4, stop);
    };
    if (n == 0) {
        if (deep && scale == 1)
            if (const auto i = third(*leaf.source, px, stop); !i.isNull()) return i;
        return whole(5);
    }
    const auto& s = all[n - 1];
    if (s.what == "cut" || cutAt(leaf.recipe, n) == n)
        return whole(0);
    if (cutAt(leaf.recipe, n))                                 // its size is known only at full size, and so is all that comes after it
        return whole(0);
    if (s.what == "resolution")
        return made(leaf, n - 1, scale, px, deep, stop);
    if (s.what == "invert")
        return Develop::inverted(made(leaf, n - 1, scale, px, deep, stop));
    const auto was = sizeAfter(leaf, n - 1);
    const auto old = pixels(QRectF(QPointF(), was), scale);    // all of the picture before this step, at this scale
    if (s.what == "light") {
        const auto   l     = Develop::Light::read(s.how);
        const double sigma = Develop::softness(was) * scale;
        const int    rim   = l.sharpness > 0 ? Develop::reach(sigma) : 0;
        const auto   with  = px.adjusted(-rim, -rim, rim, rim) & old;
        auto         i     = Develop::lit(made(leaf, n - 1, scale, with, deep, stop), l, stop, sigma);
        return with == px || i.isNull() ? i : i.copy(px.translated(-with.topLeft()));
    }
    if (s.what == "turn") {
        const int q = ((s.how["quarters"].toInt() % 4) + 4) % 4, w = old.width(), h = old.height();
        const QRect back = q == 1 ? QRect(px.y(), h - px.x() - px.width(), px.height(), px.width()) : q == 2 ? QRect(w - px.x() - px.width(), h - px.y() - px.height(), px.width(), px.height()) : q == 3 ? QRect(w - px.y() - px.height(), px.x(), px.height(), px.width()) : px;
        return Develop::turned(made(leaf, n - 1, scale, back, deep, stop), q);
    }
    if (s.what == "mirror") {
        const bool down = s.how["upsideDown"].toBool();
        return Develop::mirrored(made(leaf, n - 1, scale, down ? QRect(px.x(), old.height() - px.y() - px.height(), px.width(), px.height()) : QRect(old.width() - px.x() - px.width(), px.y(), px.width(), px.height()), deep, stop), down);
    }
    if (const auto at = shifted(s, was))
        return made(leaf, n - 1, scale, px.translated(int(std::lround(at->x() * scale)), int(std::lround(at->y() * scale))), deep, stop);
    if (s.what == "scale") {
        const auto to = Recipe::size(was, s);
        const double kx = to.width() / was.width(), ky = to.height() / was.height();
        if (scale <= 1 && !deep && std::abs(kx / ky - 1) < 2e-3) return made(leaf, n - 1, scale * kx, px, deep, stop);
    }
    // Colours that are looked for are looked for in enough pixels to find the same shape.
    int least = 5;
    for (qsizetype i = 0; i < n; ++i)
        if (looks(all[i])) { least = 0; while (least < 5 && was.width() * was.height() / std::pow(4, least + 1) > 12e6) ++least; }
    return whole(least);
}

QImage Press::picture(const Leaf& leaf, const Stop& stop, bool deep) {
    return leaf.source ? bare(leaf, 1, {}, stop, deep) : QImage();
}

QImage Press::bare(const Leaf& leaf, double scale, const QRectF& given, const Stop& stop, bool deep) {
    const QRectF whole(QPointF(), leaf.size), area = given.isEmpty() ? whole : given & whole;
    if (area.isEmpty())
        return {};
    QByteArray gone;
    for (const auto& r : leaf.goneAt)
        gone += QByteArray::number(r.x(), 'f', 2) + QByteArray::number(r.y(), 'f', 2) + ';';
    // A field that was filled in changes the page too: its rev says so.
    const auto key = QByteArray::number(leaf.source ? leaf.source->serial : 0) + '|' + '/' + QByteArray::number(leaf.page) + '/' + leaf.recipe.key() + '/' + QByteArray::number(scale, 'g', 12) + '/' + gone + '/'
        + QByteArray::number(area.x(), 'f', 2) + ',' + QByteArray::number(area.y(), 'f', 2) + ',' + QByteArray::number(area.width(), 'f', 2) + ',' + QByteArray::number(area.height(), 'f', 2)
        + (leaf.source && leaf.source->pdf && leaf.source->pdf->hasFields() ? '/' + QByteArray::number(leaf.rev) : QByteArray());
    if (!deep) {
        const QMutexLocker held(&m_lock);
        if (const auto* i = m_parts.object(key))
            return *i;
    }
    QImage     out;
    const auto px = pixels(area, scale);
    if (!leaf.source) {
        out = QImage(px.size(), QImage::Format_RGB32);
        out.fill(Qt::white);
    } else if (leaf.source->pdf)
        out = leaf.source->pdf->render(leaf.page, scale, area, leaf.goneAt, stop);
    else {
        const auto n = leaf.recipe.steps.size();
        if (deep && n) {                                       // a few lines at a time with sixteen bits, or a large picture would fill the memory
            const bool keeps = leaf.source->info.depth >= 16;
            const auto gone  = qScopeGuard([&] { const QMutexLocker held(&m_lock); m_third = {}; });
            if (double(px.width()) * px.height() > double(large)) rest(); // what the window had of it is read again when it is looked at
            for (int y = 0; y < px.height(); y += STRIP) {
                const QRect some(px.x(), px.y() + y, px.width(), std::min(STRIP, px.height() - y));
                auto        part = made(leaf, n, scale, some, true, stop);
                if (part.isNull()) return {};
                const bool clear = part.hasAlphaChannel();
                part = part.convertToFormat(keeps ? (clear ? QImage::Format_RGBA64 : QImage::Format_RGBX64) : clear ? QImage::Format_ARGB32 : QImage::Format_RGB32);
                if (out.isNull()) {
                    out = QImage(px.size(), part.format());
                    if (out.isNull()) throw Trouble("There is not enough memory for this image.");
                    out.setColorSpace(part.colorSpace());
                    out.setDotsPerMeterX(part.dotsPerMeterX());
                    out.setDotsPerMeterY(part.dotsPerMeterY());
                }
                for (int i = 0; i < std::min(part.height(), some.height()); ++i) memcpy(out.scanLine(y + i), part.constScanLine(i), size_t(std::min(part.bytesPerLine(), out.bytesPerLine())));
            }
        } else
            out = made(leaf, n, scale, px, deep, stop);
        if (!out.isNull() && out.size() != px.size()) out = out.copy(QRect(QPoint(), px.size()));
        if (scale == 1 && area == whole && !out.isNull() && !leaf.recipe.empty()) // what a step says about it, and what it had
            if (const auto dpi = leaf.recipe.dpi(); dpi > 0) { out.setDotsPerMeterX(int(std::lround(dpi / 0.0254))); out.setDotsPerMeterY(out.dotsPerMeterX()); }
    }
    if (out.isNull() || (stop && stop()))
        return {};
    if (deep || out.sizeInBytes() > (40 << 20))                // for a file: once; or as large as the original, which is kept
        return out;
    const QMutexLocker held(&m_lock);
    m_parts.insert(key, new QImage(out), std::max<qsizetype>(1, out.sizeInBytes() >> 10));
    return out;
}

QImage Press::below(const Leaf& leaf, const QRectF& a, double scale) { // for the loupe: past the edge of the page there is nothing
    const auto part = a & QRectF(QPointF(), leaf.size);
    QImage     all(pixels(QRectF(QPointF(), a.size()), scale).size(), QImage::Format_RGB32);
    all.fill(Qt::white);
    if (const auto i = bare(leaf, scale, part, {}); !i.isNull())
        QPainter(&all).drawImage(QPointF((part.x() - a.x()) * scale, (part.y() - a.y()) * scale), i);
    return all;
}

QImage Press::sheet(const Order& o, const Stop& stop) {
    auto leaf = o.leaf;
    if (o.live && o.live->what == "light" && !leaf.recipe.empty() && leaf.recipe.steps.last().what == "light")
        leaf.recipe.steps.removeLast();                        // the sliders that move take the place of those that were set
    const auto   way = leaf.shown(), back = way.inverted();
    const QSizeF seen = leaf.seen();
    const auto   area = o.area.isEmpty() ? QRectF(QPointF(), seen) : o.area & QRectF(QPointF(), seen);
    if (area.isEmpty() || !(o.scale > 0))
        return {};
    auto base = bare(leaf, o.scale, back.mapRect(area), stop, o.file);
    if (base.isNull())
        return {};
    if (o.live)
        base = o.live->what == "light" ? Develop::lit(base, Develop::Light::read(o.live->how), stop, Develop::softness(leaf.size) * o.scale) : Recipe::run(base, *o.live, stop);
    if (leaf.turn % 4)
        base = Develop::turned(base, leaf.turn);
    if (base.isNull() || (stop && stop()))
        return {};
    if (!((o.marks && !leaf.marks.isEmpty()) || !o.prints.isEmpty()))
        return base;
    const bool deep = base.depth() >= 64;
    QImage     out  = base.convertToFormat(base.hasAlphaChannel() ? (deep ? QImage::Format_RGBA64_Premultiplied : QImage::Format_ARGB32_Premultiplied) : deep ? QImage::Format_RGBX64 : QImage::Format_RGB32);
    if (out.constBits() == base.constBits())
        out = out.copy();
    out.setDotsPerMeterX(base.dotsPerMeterX());
    out.setDotsPerMeterY(base.dotsPerMeterY());
    const auto below = [&](const QRectF& a, double scale) { return this->below(leaf, a, scale); };
    QPainter   p(&out);
    const auto px = pixels(area, o.scale);
    p.translate(-px.topLeft());
    p.scale(o.scale, o.scale);
    if (o.marks) {
        p.save();
        p.setTransform(way, true);
        Draw::all(p, leaf.marks, {QRectF(QPointF(), leaf.size), below, o.scale, o.file});
        p.restore();
    }
    Draw::all(p, o.prints, {QRectF(QPointF(), seen), {}, o.scale, o.file});
    return out;
}
