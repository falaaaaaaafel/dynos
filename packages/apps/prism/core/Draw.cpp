#include "Draw.hpp"
#include "Lens.hpp"
#include "Smooth.hpp"

#include <QCoreApplication>
#include <QDate>
#include <QFontMetricsF>
#include <QPainterPath>
#include <QTextLayout>
#include <algorithm>
#include <cmath>

namespace {
    constexpr double EM = 100;                                 // letters are laid out at this size and scaled, so a line breaks at the same word in every size
    double length(const QPointF& p) { return std::hypot(p.x(), p.y()); }
    QTransform turned(const Mark& m) { const auto c = m.box.center(); return m.turn == 0 ? QTransform() : QTransform().translate(c.x(), c.y()).rotate(m.turn).translate(-c.x(), -c.y()); }

    QPen penOf(const Mark& m) {
        QPen pen(m.line, m.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        if (m.dash == 1)
            pen.setDashPattern({3, 2.4});                      // in line widths, with the round ends on top
        else if (m.dash == 2)
            pen.setDashPattern({0.01, 2});
        return pen;
    }

    // Lines of text in units of EM. Returns how high they are; paints if there is a painter.
    double lay(const Mark& m, const QString& words, double wide, QPainter* p, double* used = nullptr) {
        QTextLayout layout;
        layout.setFont(Draw::fontOf(m));
        layout.setCacheEnabled(true);
        QTextOption option(m.align == 1 ? Qt::AlignHCenter : m.align == 2 ? Qt::AlignRight : Qt::AlignLeft);
        option.setWrapMode(wide > 0 ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::NoWrap);
        layout.setTextOption(option);
        double y = 0, most = 0;
        for (const auto& part : words.split('\n')) {
            layout.setText(part);
            layout.beginLayout();
            for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
                line.setLineWidth(wide > 0 ? wide : 1e6);
                line.setPosition({0, 0});
                most = std::max(most, line.naturalTextWidth());
                if (p) {
                    const double x = m.align == 0 || wide <= 0 ? 0 : (wide - line.naturalTextWidth()) * (m.align == 1 ? 0.5 : 1);
                    const auto   piece = part.mid(line.textStart(), line.textLength());
                    p->drawText(QPointF(x, y + line.ascent()), piece);
                }
                y += EM * 1.25;
            }
            layout.endLayout();
        }
        if (used)
            *used = most;
        return y;
    }

    void words(QPainter& p, const Mark& m, const QRectF& in, const QColor& ink) {
        if (m.text.isEmpty())
            return;
        p.save();
        const double k = m.size / EM;
        p.translate(in.topLeft());
        p.scale(k, k);
        p.setFont(Draw::fontOf(m));
        p.setPen(ink);
        lay(m, m.text, in.width() / k, &p);
        p.restore();
    }

    void head(QPainter& p, const QPointF& tip, const QPointF& from, double width, const QColor& ink) { // of an arrow
        const QPointF d = tip - from;
        const double  l = length(d);
        if (l < 1e-6)
            return;
        const QPointF u = d / l, n(-u.y(), u.x());
        const double  deep = std::max(width * 3.6, 5.), half = deep * 0.62;
        QPainterPath  path;                                    // two straight sides and a waist, drawn with the pen so that its corners are round
        path.moveTo(tip);
        path.lineTo(tip - u * deep + n * half);
        path.lineTo(tip - u * deep * 0.72);
        path.lineTo(tip - u * deep - n * half);
        path.closeSubpath();
        p.setPen(QPen(ink, width * 0.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(ink);
        p.drawPath(path);
    }

    void line(QPainter& p, const Mark& m) {
        auto         path = m.spine();
        const double back = std::max(m.width * 3.6, 5.) * 0.72 / std::max(1e-6, path.length()); // the line ends inside the head
        if (m.kind == Mark::Arrow && m.points.size() >= 2) {
            const bool    end = m.ends == 1 || m.ends == 2, start = m.ends == 2 || m.ends == 3;
            const double  a = start ? std::min(0.45, back) : 0, b = end ? std::max(0.55, 1 - back) : 1;
            const QPointF pa = path.pointAtPercent(a), pb = path.pointAtPercent(b), first = m.points[0], last = m.points[1];
            QPainterPath  cut(pa);
            for (int i = 1; i <= 24; ++i)
                cut.lineTo(path.pointAtPercent(a + (b - a) * i / 24));
            p.setPen(penOf(m));
            p.setBrush(Qt::NoBrush);
            p.drawPath(m.points.size() > 2 && length(m.points[2]) > 0.01 ? cut : [&] { QPainterPath s(pa); s.lineTo(pb); return s; }());
            if (end)
                head(p, last, pb, m.width, m.line);
            if (start)
                head(p, first, pa, m.width, m.line);
            return;
        }
        p.setPen(penOf(m));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }

    void note(QPainter& p, const Mark& m) {                    // a small sheet with a folded corner
        const auto   b = m.box;
        const double s = std::min(b.width(), b.height()), fold = s * 0.3, r = s * 0.12;
        QPainterPath path;
        path.moveTo(b.left() + r, b.top());
        path.lineTo(b.right() - r, b.top());
        path.quadTo(b.topRight(), {b.right(), b.top() + r});
        path.lineTo(b.right(), b.bottom() - fold);
        path.lineTo(b.right() - fold, b.bottom());
        path.lineTo(b.left() + r, b.bottom());
        path.quadTo(b.bottomLeft(), {b.left(), b.bottom() - r});
        path.lineTo(b.left(), b.top() + r);
        path.quadTo(b.topLeft(), {b.left() + r, b.top()});
        const QColor edge = m.line.darker(135);
        p.setPen(QPen(edge, s * 0.045, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(m.line);
        p.drawPath(path);
        QPainterPath corner;
        corner.moveTo(b.right(), b.bottom() - fold);
        corner.lineTo(b.right() - fold, b.bottom() - fold);
        corner.lineTo(b.right() - fold, b.bottom());
        p.setBrush(m.line.darker(112));
        p.drawPath(corner);
        p.setPen(QPen(edge, s * 0.06, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 3; ++i)
            p.drawLine(QPointF(b.left() + s * 0.24, b.top() + s * (0.28 + 0.17 * i)), QPointF(b.left() + s * (i == 2 ? 0.5 : 0.76), b.top() + s * (0.28 + 0.17 * i)));
    }

    void stamp(QPainter& p, const Mark& m) {
        const auto   b = m.box;
        const double w = std::max(m.size * 0.11, 0.3);
        p.setPen(QPen(m.line, w));
        p.setBrush(m.fill);
        p.drawRoundedRect(b.adjusted(w / 2, w / 2, -w / 2, -w / 2), m.size * 0.28, m.size * 0.28);
        words(p, m, QRectF(b.left(), b.center().y() - m.size * 0.625 * (1 + int(m.text.count('\n'))), b.width(), b.height()), m.line);
    }

    void tick(QPainter& p, const Mark& m) {                    // what goes into the boxes of a form
        const auto   b = m.box;
        const double s = std::min(b.width(), b.height()), w = s * 0.13;
        const auto   at = [&](double x, double y) { return QPointF(b.left() + b.width() * x, b.top() + b.height() * y); };
        p.setPen(QPen(m.line, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        if (m.sign == "cross") {
            p.drawLine(at(0.2, 0.2), at(0.8, 0.8));
            p.drawLine(at(0.8, 0.2), at(0.2, 0.8));
        } else if (m.sign == "dot") {
            p.setPen(Qt::NoPen);
            p.setBrush(m.line);
            p.drawEllipse(b.center(), b.width() * 0.3, b.height() * 0.3);
        } else if (m.sign == "ring")
            p.drawEllipse(b.adjusted(w / 2, w / 2, -w / 2, -w / 2));
        else if (m.sign == "dash")
            p.drawLine(at(0.15, 0.5), at(0.85, 0.5));
        else
            p.drawPolyline(QPolygonF{at(0.17, 0.54), at(0.4, 0.78), at(0.84, 0.24)});
    }

    void step(QPainter& p, const Mark& m) {
        const auto   b = m.box;
        const QColor ink = m.line.lightnessF() > 0.7 ? QColor("#1d1d1f") : QColor(Qt::white);
        p.setPen(Qt::NoPen);
        p.setBrush(m.line);
        p.drawEllipse(b);
        Mark n = m;
        n.text  = QString::number(m.corners);
        n.bold  = true;
        n.align = 1;
        n.size  = b.height() * (n.text.size() > 2 ? 0.4 : 0.56);
        words(p, n, QRectF(b.left(), b.center().y() - n.size * 0.63, b.width(), b.height()), ink);
    }

    void measured(QPainter& p, const Mark& m) {
        QPen pen(m.line, m.width, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        QPointF at;
        if (m.kind == Mark::Length) {
            const QPointF a = m.points[0], b = m.points[1], d = b - a;
            const double  l = std::max(1e-6, length(d));
            const QPointF n = QPointF(-d.y(), d.x()) / l * m.size * 0.45;
            p.drawLine(a, b);
            p.drawLine(a - n, a + n);
            p.drawLine(b - n, b + n);
            at = (a + b) / 2;
        } else {
            const QPointF c = m.points[1], a = m.points[0] - c, b = m.points[2] - c;
            const double  r = std::min({length(a), length(b), m.size * 2.2});
            p.drawPolyline(m.points);
            const double from = -std::atan2(a.y(), a.x()) * 180 / M_PI;
            double       span = -std::atan2(b.y(), b.x()) * 180 / M_PI - from;
            while (span > 180) span -= 360;
            while (span < -180) span += 360;
            p.drawArc(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), int(from * 16), int(span * 16));
            const double middle = -(from + span / 2) * M_PI / 180;
            at = c + QPointF(std::cos(middle), std::sin(middle)) * (r + m.size * 1.4);
        }
        if (m.text.isEmpty())
            return;
        Mark n = m;
        n.align = 1;
        const auto   s = Draw::wordSize(n, 0);
        const QRectF b(at - QPointF(s.width() / 2 + m.size * 0.4, s.height() / 2 + m.size * 0.1), QSizeF(s.width() + m.size * 0.8, s.height() + m.size * 0.2));
        p.setPen(Qt::NoPen);                                   // the words stand on a pill of the line's colour
        p.setBrush(m.line);
        p.drawRoundedRect(b, b.height() / 2, b.height() / 2);
        words(p, n, QRectF(b.left(), b.top() + m.size * 0.1, b.width(), s.height()), m.line.lightnessF() > 0.7 ? QColor("#1d1d1f") : QColor(Qt::white));
    }

    void loupe(QPainter& p, const Mark& m, const Draw::Scene& scene) {
        const auto   b = m.box;
        const double r = b.width() / 2;
        const Lens   lens(m.power);
        if (scene.below) {
            // Sharp in the middle, where a unit of the page is `power` units wide.
            const double reach = lens.reach() * r, scale = std::min(scene.scale * m.power, 2400 / std::max(1., 2 * reach));
            const auto   sharp = scene.below(QRectF(b.center() - QPointF(reach, reach), QSizeF(2 * reach, 2 * reach)), scale);
            const int    size  = std::clamp(int(std::ceil(2 * r * scene.scale)), 8, 2400);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(b, lens.look(sharp, lens.reach(), size));
        }
        const double w = std::max(m.width, 0.5);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 46), w * 0.35));
        p.drawEllipse(b);
        p.setPen(QPen(m.line, w));
        p.drawEllipse(b.adjusted(-w * 0.6, -w * 0.6, w * 0.6, w * 0.6));
    }

    void plain(QPainter& p, const Mark& m, const Draw::Scene& scene) {
        switch (m.kind) {
            case Mark::Pen: p.setPen(penOf(m)); p.setBrush(Qt::NoBrush); p.drawPath(m.spine()); break;
            case Mark::Marker: {
                p.setCompositionMode(QPainter::CompositionMode_Multiply);
                auto pen = QPen(m.line, m.width, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin);
                p.setPen(pen);
                p.setBrush(Qt::NoBrush);
                p.drawPath(m.spine());
                break;
            }
            case Mark::Highlight:
                p.setCompositionMode(QPainter::CompositionMode_Multiply);
                p.setPen(Qt::NoPen);
                p.setBrush(m.line);
                for (const auto& r : m.rects)
                    p.drawRoundedRect(r, r.height() * 0.12, r.height() * 0.12);
                break;
            case Mark::Underline:
            case Mark::Strike:
                p.setBrush(Qt::NoBrush);
                for (const auto& r : m.rects) {
                    p.setPen(QPen(m.line, std::max(0.6, r.height() * 0.075)));
                    const double y = m.kind == Mark::Underline ? r.bottom() - r.height() * 0.06 : r.top() + r.height() * 0.54;
                    p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
                }
                break;
            case Mark::Line:
            case Mark::Arrow: line(p, m); break;
            case Mark::Text: {
                if (m.fill.alpha() > 0) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(m.fill);
                    p.drawRoundedRect(m.box, m.size * 0.2, m.size * 0.2);
                }
                const double g = Draw::room(m);
                words(p, m, m.box.adjusted(g, g, -g, -g), m.line);
                break;
            }
            case Mark::Note: note(p, m); break;
            case Mark::Rect:
            case Mark::Oval:
            case Mark::Polygon:
            case Mark::Star:
            case Mark::Speech: {
                auto upright = m;                              // the painter is turned already
                upright.turn = 0;
                p.setPen(m.width > 0 ? penOf(m) : QPen(Qt::NoPen));
                p.setBrush(m.fill);
                p.drawPath(Draw::outline(upright));
                if (m.kind == Mark::Speech) {
                    const double g = Draw::room(m);
                    const auto   s = Draw::wordSize(m, m.box.width() - 2 * g);
                    words(p, m, QRectF(m.box.left() + g, std::max(m.box.top() + g, m.box.center().y() - s.height() / 2), m.box.width() - 2 * g, m.box.height()), m.fill.alpha() > 60 && m.fill.lightnessF() < 0.45 ? QColor(Qt::white) : QColor("#1d1d1f"));
                }
                break;
            }
            case Mark::Loupe: loupe(p, m, scene); break;
            case Mark::Stamp: stamp(p, m); break;
            case Mark::Step: step(p, m); break;
            case Mark::Tick: tick(p, m); break;
            case Mark::Sign:
                if (m.image.isNull()) {
                    // The strokes are kept in a box from 0 to 1 each way as wide as they are drawn; a gap is a point at NaN's place: (-1, -1).
                    p.setPen(Qt::NoPen);
                    p.setBrush(m.line);
                    QPolygonF stroke;
                    const auto put = [&] { if (!stroke.isEmpty()) p.drawPath(Smooth::ribbon(stroke, m.width * m.box.height())); stroke.clear(); };
                    for (const auto& q : m.points)
                        if (q.x() < 0) put();
                        else stroke << QPointF(m.box.left() + q.x() * m.box.width(), m.box.top() + q.y() * m.box.height());
                    put();
                    break;
                }
                [[fallthrough]];
            case Mark::Picture: p.setRenderHint(QPainter::SmoothPixmapTransform); p.drawImage(m.box, m.image); break;
            case Mark::Length:
            case Mark::Angle: measured(p, m); break;
            case Mark::Redact:
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(Qt::black));
                p.drawRect(m.box);
                if (!scene.file) {                             // it is not gone yet: a thin line says that it can still be taken back
                    p.setPen(QPen(QColor(255, 255, 255, 110), 1 / scene.scale));
                    p.setBrush(Qt::NoBrush);
                    const double g = 2.5 / scene.scale;
                    if (m.box.width() > 4 * g && m.box.height() > 4 * g)
                        p.drawRect(m.box.adjusted(g, g, -g, -g));
                }
                break;
            case Mark::Spot:
            case Mark::KINDS: break;
        }
    }

    // A soft shadow: the mark's own shape, blurred three times with a box of width w. That is a bell curve of σ² = 3·(w² - 1)/12.
    void shade(QPainter& p, const Mark& m, const Draw::Scene& scene) {
        const double deep = 5 * std::max(1., m.width / 3), scale = std::min(scene.scale, 1500 / std::max(1., std::max(m.painted().width(), m.painted().height())));
        const auto   area = m.painted();
        QImage       shape((area.size() * scale).toSize().expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
        shape.fill(Qt::transparent);
        {
            QPainter q(&shape);
            q.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            q.scale(scale, scale);
            q.translate(-area.topLeft());
            if (Mark::boxed(m.kind))
                q.setTransform(turned(m), true);
            auto only  = m;
            only.kind  = m.kind == Mark::Loupe ? Mark::Oval : m.kind;
            if (m.kind == Mark::Loupe)
                only.fill = Qt::black;
            plain(q, only, {scene.page, {}, scale, true});
        }
        auto      a = shape.convertToFormat(QImage::Format_Alpha8);
        const int r = std::max(1, int(deep * scale * 0.5));
        for (int round = 0; round < 3; ++round)
            for (const bool down : {false, true}) {
                const int         n = down ? a.height() : a.width(), lines = down ? a.width() : a.height();
                const qsizetype   step = down ? a.bytesPerLine() : 1;
                std::vector<uchar> was(size_t(n), 0);
                for (int l = 0; l < lines; ++l) {
                    uchar* at = a.bits() + (down ? l : l * a.bytesPerLine());
                    for (int i = 0; i < n; ++i)
                        was[size_t(i)] = at[i * step];
                    int sum = 0;
                    for (int i = -r; i < n; ++i) {
                        if (i + r < n) sum += was[size_t(i + r)];
                        if (i - r - 1 >= 0) sum -= was[size_t(i - r - 1)];
                        if (i >= 0) at[i * step] = uchar(sum / (2 * r + 1));
                    }
                }
            }
        QImage dark(a.size(), QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < a.height(); ++y) {
            const auto* from = a.constScanLine(y);
            auto*       to   = reinterpret_cast<QRgb*>(dark.scanLine(y));
            for (int x = 0; x < a.width(); ++x)
                to[x] = qRgba(0, 0, 0, from[x] * 42 / 100);
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(area.translated(0, deep * 0.45), dark);
    }
}

QFont Draw::fontOf(const Mark& m) {
    QFont f(m.font);
    f.setPixelSize(int(EM));
    f.setWeight(m.bold ? QFont::Bold : QFont::Normal);
    f.setItalic(m.italic);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}
double Draw::room(const Mark& m) { return m.kind == Mark::Speech ? m.size * 0.7 : m.fill.alpha() > 0 ? m.size * 0.45 : m.size * 0.15; }
QSizeF Draw::wordSize(const Mark& m, double wide) {
    double       used = 0;
    const double k = m.size / EM, high = lay(m, m.text.isEmpty() ? QStringLiteral(" ") : m.text, wide > 0 ? wide / k : 0, nullptr, &used);
    return {used * k + (wide > 0 ? 0 : k), high * k};
}
Mark Draw::fitted(Mark m) {
    const double  g = room(m);
    const QPointF top = turned(m).map(m.box.topLeft());
    if (m.kind == Mark::Text) {
        // `align` 0 with a box that was only clicked is as wide as its words; one that was drawn keeps its width.
        const auto s = wordSize(m, m.box.width() - 2 * g);
        m.box.setHeight(std::max(s.height(), m.size * 1.25) + 2 * g);
    } else if (m.kind == Mark::Stamp) {
        const auto    s = wordSize(m, 0);
        const QPointF c = m.box.center();
        m.box           = QRectF(c - QPointF(s.width() / 2 + m.size * 0.55, s.height() / 2 + m.size * 0.18), QSizeF(s.width() + m.size * 1.1, s.height() + m.size * 0.36));
        return m;
    } else
        return m;
    if (m.turn != 0)                                           // its upper left corner stays
        m.box.translate(top - turned(m).map(m.box.topLeft()));
    return m;
}

QPainterPath Draw::outline(const Mark& m) {
    QPainterPath path;
    const auto   b = m.box;
    const auto   c = b.center();
    if (m.kind == Mark::Oval)
        path.addEllipse(b);
    else if (m.kind == Mark::Polygon || m.kind == Mark::Star) {
        // On a circle, then stretched so that it fills its box from edge to edge.
        QPolygonF p;
        const int n = m.kind == Mark::Star ? 2 * m.corners : m.corners;
        for (int i = 0; i < n; ++i) {
            const double a = 2 * M_PI * i / n, r = m.kind == Mark::Star && i % 2 ? m.power : 1;
            p << QPointF(std::sin(a) * r, -std::cos(a) * r);
        }
        if (m.kind == Mark::Polygon) {
            const auto is = p.boundingRect();
            p = QTransform().translate(b.x(), b.y()).scale(b.width() / is.width(), b.height() / is.height()).translate(-is.x(), -is.y()).map(p);
        } else
            p = QTransform().translate(c.x(), c.y()).scale(b.width() / 2, b.height() / 2).map(p);
        path.addPolygon(p);
        path.closeSubpath();
    } else if (m.kind == Mark::Speech) {
        const double r = std::min({b.width(), b.height()}) * 0.22;
        path.addRoundedRect(b, r, r);
        // The tail leaves the box towards the tip, as wide as a third of the shorter side at its root.
        const QPointF tip = c + m.tip;
        if (!b.adjusted(2, 2, -2, -2).contains(tip) && length(m.tip) > 1) {
            const QPointF u = m.tip / length(m.tip), n(-u.y(), u.x());
            const double  half = std::min(b.width(), b.height()) * 0.17;
            QPainterPath  tail;
            const QPointF root = c + QPointF(std::clamp(m.tip.x() * 0.5, -b.width() / 2 + half + r * 0.6, b.width() / 2 - half - r * 0.6), std::clamp(m.tip.y() * 0.5, -b.height() / 2 + half + r * 0.3, b.height() / 2 - half - r * 0.3));
            tail.moveTo(root + n * half);
            tail.quadTo(root + (tip - root) * 0.55 + n * half * 0.25, tip);
            tail.quadTo(root + (tip - root) * 0.55 - n * half * 0.35, root - n * half);
            tail.closeSubpath();
            path = path.united(tail);
        }
    } else
        path.addRect(b);
    return turned(m).map(path);
}

void Draw::one(QPainter& p, const Mark& m, const Scene& scene) {
    p.save();
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.setOpacity(p.opacity() * m.opacity);
    if (m.shadow && m.kind != Mark::Spot && m.kind != Mark::Redact && !Mark::onWords(m.kind) && m.kind != Mark::Marker)
        shade(p, m, scene);
    if (Mark::boxed(m.kind) && m.kind != Mark::Redact)
        p.setTransform(turned(m), true);
    plain(p, m, scene);
    p.restore();
}

void Draw::spots(QPainter& p, const QList<Mark>& marks, const Scene& scene) {
    QPainterPath dark, light;
    double       deep = 0;
    light.setFillRule(Qt::WindingFill);
    for (const auto& m : marks)
        if (m.kind == Mark::Spot) {
            QPainterPath hole;
            if (m.sign == "rect")
                hole.addRoundedRect(m.box, std::min(m.box.width(), m.box.height()) * 0.08, std::min(m.box.width(), m.box.height()) * 0.08);
            else
                hole.addEllipse(m.box);
            light = light.united(hole);
            deep  = std::max(deep, m.opacity);
        }
    if (light.isEmpty())
        return;
    dark.addRect(scene.page);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor::fromRgbF(0, 0, 0, float(0.58 * deep)));
    p.drawPath(dark.subtracted(light));
    p.restore();
}

void Draw::all(QPainter& p, const QList<Mark>& marks, const Scene& scene) {
    bool lit = false;
    for (const auto& m : marks)
        if (m.kind == Mark::Spot) {
            if (!std::exchange(lit, true))
                spots(p, marks, scene);
        } else
            one(p, m, scene);
}

QList<Draw::Tool> Draw::stamps() {
    const QColor red("#c9252d"), green("#1c7a3e"), blue("#1f5fbf"), grey("#5b6068");
    return {{"approved", "Approved", "APPROVED", green}, {"paid", "Paid", "PAID", green}, {"reviewed", "Reviewed", "REVIEWED", blue}, {"received", "Received", "RECEIVED\n" + QDate::currentDate().toString("d MMM yyyy"), blue}, {"copy", "Copy", "COPY", grey}, {"draft", "Draft", "DRAFT", grey},
            {"confidential", "Confidential", "CONFIDENTIAL", red}, {"rejected", "Rejected", "REJECTED", red}, {"void", "Void", "VOID", red}, {"sign", "Sign Here", "SIGN HERE", red}, {"date", "Today's Date", QDate::currentDate().toString("d MMMM yyyy"), grey}};
}
QList<Draw::Tool> Draw::ticks() {
    const QColor ink("#1d1d1f");
    return {{"tick", "Checkmark", "", ink}, {"cross", "Cross", "", ink}, {"dot", "Dot", "", ink}, {"ring", "Circle", "", ink}, {"dash", "Dash", "", ink}};
}
