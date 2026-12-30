#include "Mark.hpp"
#include "Smooth.hpp"

#include <QJsonArray>
#include <QPainterPath>
#include <QTransform>
#include <algorithm>
#include <cmath>

namespace {
    struct Is { const char *name, *title; bool boxed; };
    constexpr Is IS[] = {{"pen", "Drawing", false}, {"marker", "Marker", false}, {"highlight", "Highlight", false}, {"underline", "Underline", false}, {"strike", "Strikethrough", false},
                         {"text", "Text", true}, {"note", "Note", true}, {"line", "Line", false}, {"arrow", "Arrow", false}, {"rect", "Rectangle", true}, {"oval", "Oval", true},
                         {"polygon", "Polygon", true}, {"star", "Star", true}, {"speech", "Speech Bubble", true}, {"loupe", "Loupe", true}, {"spot", "Mask", true}, {"stamp", "Stamp", true},
                         {"step", "Number", true}, {"tick", "Checkmark", true}, {"sign", "Signature", true}, {"picture", "Image", true}, {"length", "Length", false}, {"angle", "Angle", false}, {"redact", "Redaction", true}};
    static_assert(std::size(IS) == Mark::KINDS);

    QTransform about(const QPointF& c, double degrees) { return QTransform().translate(c.x(), c.y()).rotate(degrees).translate(-c.x(), -c.y()); }
    double     length(const QPointF& p) { return std::hypot(p.x(), p.y()); }
    // Coordinates of numbers that a file may hold: neither endless nor absurd.
    double     sane(double v, double most = 1e6) { return std::isfinite(v) ? std::clamp(v, -most, most) : 0; }
    QJsonArray write(const QPolygonF& p) {
        QJsonArray a;
        for (const auto& q : p)
            a << std::round(q.x() * 1000) / 1000 << std::round(q.y() * 1000) / 1000;
        return a;
    }
    QPolygonF readPoints(const QJsonValue& v) {
        const auto a = v.toArray();
        QPolygonF  p;
        for (qsizetype i = 0; i + 1 < std::min<qsizetype>(a.size(), 400000); i += 2)
            p << QPointF(sane(a[i].toDouble()), sane(a[i + 1].toDouble()));
        return p;
    }
    QJsonArray write(const QRectF& r) { return {r.x(), r.y(), r.width(), r.height()}; }
    QRectF     readRect(const QJsonValue& v) {
        const auto a = v.toArray();
        return QRectF(sane(a.at(0).toDouble()), sane(a.at(1).toDouble()), sane(a.at(2).toDouble()), sane(a.at(3).toDouble())).normalized();
    }
    constexpr double TURNER = 22;                              // how far the handle that turns stands above the box
}

QString Mark::name(Kind k) { return k < KINDS ? QString::fromLatin1(IS[k].name) : QString(); }
QString Mark::title(Kind k) { return k < KINDS ? QString::fromLatin1(IS[k].title) : QString(); }
bool    Mark::boxed(Kind k) { return k < KINDS && IS[k].boxed; }
Mark::Kind Mark::kindOf(const QString& name) {
    for (int k = 0; k < KINDS; ++k)
        if (name == QLatin1String(IS[k].name))
            return Kind(k);
    return KINDS;
}

QRectF Mark::bounds() const {
    if (onWords(kind)) {
        QRectF all;
        for (const auto& r : rects)
            all = all.united(r);
        return all;
    }
    if (!boxed(kind))
        return kind == Line || kind == Arrow ? spine().boundingRect() : points.boundingRect();
    QRectF all = turn == 0 ? box : about(box.center(), turn).mapRect(box);
    if (kind == Speech)
        all = all.united(QRectF(about(box.center(), turn).map(box.center() + tip), QSizeF(0.01, 0.01)));
    return all;
}
QRectF Mark::painted() const {
    auto   all  = bounds();
    double more = width / 2 + 1;
    if (kind == Arrow)
        more = std::max(width * 4.5, 6.) + 1;
    else if (kind == Length || kind == Angle)
        more = size * 3 + width * 4;
    else if (kind == Redact)
        more = 0.5;
    else if (onWords(kind))
        more = 2;
    if (shadow)
        more += 14 * std::max(1., width / 3);
    return all.adjusted(-more, -more, more, more);
}

QPointF Mark::bend() const {
    if (points.size() < 2)
        return {};
    const QPointF m = (points[0] + points[1]) / 2;
    return points.size() > 2 ? m + points[2] : m;
}
QPainterPath Mark::spine() const {
    if (kind == Pen || kind == Marker)
        return Smooth::curve(points);
    QPainterPath path;
    if (points.size() < 2)
        return path;
    path.moveTo(points[0]);
    // A quadratic Bezier goes through its middle m' at t = 1/2 when its control point is m + 2·(m' - m).
    if (points.size() > 2 && length(points[2]) > 0.01)
        path.quadTo((points[0] + points[1]) / 2 + 2 * points[2], points[1]);
    else
        path.lineTo(points[1]);
    return path;
}

bool Mark::hit(const QPointF& p, double near, bool inside) const {
    if (!painted().adjusted(-near, -near, near, near).contains(p))
        return false;
    if (onWords(kind))
        return std::any_of(rects.begin(), rects.end(), [&](const QRectF& r) { return r.adjusted(-near / 2, -near / 2, near / 2, near / 2).contains(p); });
    if (!boxed(kind)) {
        QPainterPath path;
        if (kind == Length || kind == Angle)
            path.addPolygon(points);
        else
            path = spine();
        QPainterPathStroker pen;
        pen.setWidth(width + 2 * near);
        pen.setCapStyle(Qt::RoundCap);
        return pen.createStroke(path).contains(p);
    }
    const QPointF q = turn == 0 ? p : about(box.center(), -turn).map(p);
    const double  half = width / 2 + near;
    if (kind == Speech && length(q - (box.center() + tip)) < near * 2)
        return true;
    if (!box.adjusted(-half, -half, half, half).contains(q))
        return false;
    const bool hollow = (kind == Rect || kind == Oval || kind == Polygon || kind == Star) && fill.alpha() == 0;
    if (!hollow || inside)
        return true;
    if (kind == Oval) {
        const double rx = std::max(1e-6, box.width() / 2), ry = std::max(1e-6, box.height() / 2), at = std::hypot((q.x() - box.center().x()) / rx, (q.y() - box.center().y()) / ry);
        return std::abs(at - 1) * std::min(rx, ry) < half;
    }
    return kind != Rect || !box.adjusted(half, half, -half, -half).contains(q);
}

QList<QPointF> Mark::handles(double unit) const {
    if (onWords(kind) || kind == Pen || kind == Marker) {
        if (onWords(kind))
            return {};
        const auto b = bounds();
        return {b.topLeft(), {b.center().x(), b.top()}, b.topRight(), {b.right(), b.center().y()}, b.bottomRight(), {b.center().x(), b.bottom()}, b.bottomLeft(), {b.left(), b.center().y()}};
    }
    if (kind == Line || kind == Arrow)
        return points.size() < 2 ? QList<QPointF>() : QList<QPointF>{points[0], points[1], bend()};
    if (kind == Length || kind == Angle)
        return points;
    if (kind == Note)
        return {};
    const auto     by = about(box.center(), turn);
    QList<QPointF> all{box.topLeft(), {box.center().x(), box.top()}, box.topRight(), {box.right(), box.center().y()}, box.bottomRight(), {box.center().x(), box.bottom()}, box.bottomLeft(), {box.left(), box.center().y()}};
    if (kind == Redact || kind == Spot)
        return all;
    all << QPointF(box.center().x(), box.top() - TURNER * unit);
    if (kind == Speech)
        all << box.center() + tip;
    else if (kind == Star)                                     // on the inner corner next to the upper one
        all << box.center() + QPointF(std::sin(M_PI / corners) * box.width(), -std::cos(M_PI / corners) * box.height()) / 2 * std::clamp(power, 0.1, 0.95);
    else if (kind == Loupe)                                    // on its rim, from 1.2 (left) to 6 (right)
        all << box.center() + QPointF(-std::cos((power - 1.2) / 4.8 * M_PI), std::sin((power - 1.2) / 4.8 * M_PI)) * box.width() / 2;
    for (auto& p : all)
        p = by.map(p);
    return all;
}
QString Mark::handleShape(const Mark& m, int i) { return boxed(m.kind) && i == 8 ? "turn" : boxed(m.kind) && i < 8 ? "size" : "move"; }

Mark Mark::moved(const QPointF& by) const {
    Mark m = *this;
    m.box.translate(by);
    if (kind == Line || kind == Arrow) {
        for (int i = 0; i < std::min<int>(2, int(m.points.size())); ++i)
            m.points[i] += by;
    } else if (kind != Sign)                                   // those of a signature are parts of its box
        m.points.translate(by);
    for (auto& r : m.rects)
        r.translate(by);
    return m;
}

Mark Mark::pulled(int handle, const QPointF& to, bool even, bool aboutMiddle) const {
    Mark m = *this;
    if (kind == Line || kind == Arrow) {
        if (handle == 2) {
            m.points.resize(3);
            m.points[2] = to - (points[0] + points[1]) / 2;
            if (length(m.points[2]) < 0.03 * length(points[1] - points[0]))
                m.points[2] = {};                              // straight again
        } else if (handle < 2) {
            QPointF p = to;
            if (even) {                                        // in steps of 45 degrees
                const QPointF other = points[1 - handle], d = to - other;
                const double  a = std::round(std::atan2(d.y(), d.x()) / (M_PI / 4)) * (M_PI / 4);
                p = other + QPointF(std::cos(a), std::sin(a)) * length(d);
            }
            m.points[handle] = p;
            if (points.size() > 2) {                           // it keeps its bend: turned and scaled with the line
                const QPointF was = points[1] - points[0], is = m.points[1] - m.points[0];
                const double  l = QPointF::dotProduct(was, was);
                if (l > 0) {
                    const double c = QPointF::dotProduct(was, is) / l, s = (was.x() * is.y() - was.y() * is.x()) / l;
                    m.points[2] = {points[2].x() * c - points[2].y() * s, points[2].x() * s + points[2].y() * c};
                }
            }
        }
        return m;
    }
    if (kind == Length || kind == Angle) {
        if (handle < m.points.size())
            m.points[handle] = to;
        return m;
    }
    const QRectF whole = boxed(kind) ? box : bounds();
    if (handle == 8) {
        const QPointF d = to - box.center();
        m.turn = std::atan2(d.x(), -d.y()) * 180 / M_PI;
        const double step = even ? 15 : 90, near = std::round(m.turn / step) * step;
        if (even || std::abs(m.turn - near) < 3)               // upright is easy to find again
            m.turn = near;
        if (m.turn < 0)
            m.turn += 360;
        if (m.turn >= 359.999)
            m.turn = 0;
        return m;
    }
    const QPointF q = turn == 0 ? to : about(box.center(), -turn).map(to);
    if (handle == 9) {
        if (kind == Speech)
            m.tip = q - box.center();
        else if (kind == Star)
            m.power = std::clamp(2 * std::hypot((q.x() - box.center().x()) / std::max(1., box.width()), (q.y() - box.center().y()) / std::max(1., box.height())), 0.1, 0.95);
        else if (kind == Loupe) {
            const QPointF d = q - box.center();
            m.power = 1.2 + 4.8 * std::clamp(std::atan2(std::max(0., d.y()), -d.x()) / M_PI, 0., 1.);
        }
        return m;
    }
    QRectF       b    = whole;
    const bool   left = handle == 0 || handle >= 6, right = handle >= 2 && handle <= 4, top = handle <= 2, bottom = handle >= 4 && handle <= 6;
    if (left) b.setLeft(q.x());
    if (right) b.setRight(q.x());
    if (top) b.setTop(q.y());
    if (bottom) b.setBottom(q.y());
    if (aboutMiddle) {
        const QPointF c = whole.center();
        if (left || right) { const double h = std::abs((left ? b.left() : b.right()) - c.x()); b.setLeft(c.x() - h); b.setRight(c.x() + h); }
        if (top || bottom) { const double h = std::abs((top ? b.top() : b.bottom()) - c.y()); b.setTop(c.y() - h); b.setBottom(c.y() + h); }
    }
    b = b.normalized();
    const bool square = even || kind == Loupe || kind == Step || kind == Tick, keeps = kind == Picture || kind == Sign || kind == Stamp;
    if ((square || keeps) && whole.width() > 0 && whole.height() > 0) {
        const double ratio = keeps || !(kind == Loupe || kind == Step || kind == Tick) ? whole.width() / whole.height() : 1;
        double       w = b.width(), h = b.height();
        if ((left || right) && !(top || bottom)) h = w / ratio;
        else if ((top || bottom) && !(left || right)) w = h * ratio;
        else if (w / ratio > h) h = w / ratio;
        else w = h * ratio;
        const QPointF fixed(aboutMiddle || !(left || right) ? whole.center().x() : left ? whole.right() : whole.left(), aboutMiddle || !(top || bottom) ? whole.center().y() : top ? whole.bottom() : whole.top());
        const double  sx = aboutMiddle || !(left || right) ? 0.5 : q.x() < fixed.x() ? 1 : 0, sy = aboutMiddle || !(top || bottom) ? 0.5 : q.y() < fixed.y() ? 1 : 0;
        b = QRectF(fixed.x() - w * sx, fixed.y() - h * sy, w, h);
    }
    b.setWidth(std::max(b.width(), 1.));
    b.setHeight(std::max(b.height(), 1.));
    if (turn != 0 && !aboutMiddle) {                           // the corner that is not pulled stays where it is on the page
        const QPointF keep(left ? whole.right() : right ? whole.left() : whole.center().x(), top ? whole.bottom() : bottom ? whole.top() : whole.center().y());
        const QPointF now(left ? b.right() : right ? b.left() : b.center().x(), top ? b.bottom() : bottom ? b.top() : b.center().y());
        b.translate(about(whole.center(), turn).map(keep) - about(b.center(), turn).map(now));
    }
    if (boxed(kind)) {
        m.box = b;
        if (kind == Stamp || kind == Step)
            m.size = size * b.height() / std::max(1e-6, whole.height());
        return m;
    }
    const auto by = QTransform().translate(b.x(), b.y()).scale(b.width() / std::max(1e-6, whole.width()), b.height() / std::max(1e-6, whole.height())).translate(-whole.x(), -whole.y());
    m.points = by.map(points);
    return m;
}

Mark Mark::mapped(const QTransform& by) const {
    Mark         m = *this;
    const double scale = std::sqrt(std::abs(by.determinant()));
    if (kind != Sign)
        m.width *= scale;
    m.size *= scale;
    if (kind == Line || kind == Arrow) {
        const QPointF middle = points.size() > 1 ? (points[0] + points[1]) / 2 : QPointF();
        for (int i = 0; i < std::min<int>(2, int(points.size())); ++i)
            m.points[i] = by.map(points[i]);
        if (points.size() > 2)
            m.points[2] = by.map(middle + points[2]) - (m.points[0] + m.points[1]) / 2;
    } else if (kind != Sign)
        m.points = by.map(points);
    for (auto& r : m.rects)
        r = by.mapRect(r);
    if (boxed(kind)) {
        // The box turns with the page and stays a box: its middle goes where it belongs, its sides grow by the scale.
        const QPointF c = by.map(box.center()), x = by.map(box.center() + QPointF(1, 0)) - c;
        const bool    flips = by.determinant() < 0;
        m.turn = std::fmod(turn * (flips ? -1 : 1) + std::atan2(x.y(), x.x()) * 180 / M_PI + (flips ? 180 : 0) + 720, 360);
        if (flips && x.y() == 0 && x.x() < 0)                  // mirrored left to right: upright as before
            m.turn = std::fmod(-turn + 360, 360);
        else if (flips && x.y() == 0)
            m.turn = std::fmod(-turn + 360, 360);
        const QSizeF s(box.width() * length(x), box.height() * std::abs(by.determinant()) / std::max(1e-9, length(x)));
        m.box = QRectF(c - QPointF(s.width(), s.height()) / 2, s);
        if (std::abs(m.turn - 360) < 1e-6)
            m.turn = 0;
        // A quarter turn of something without an up and down is only another box.
        if (kind == Rect || kind == Oval || kind == Redact || kind == Spot || kind == Note || kind == Loupe || kind == Step) {
            const double q = std::round(m.turn / 90);
            if (std::abs(m.turn - q * 90) < 1e-6 || kind == Note || kind == Loupe || kind == Step) {
                if (int(q) % 2)
                    m.box = QRectF(c - QPointF(s.height(), s.width()) / 2, s.transposed());
                m.turn = 0;
            }
        }
        const QPointF t = by.map(box.center() + tip) - c;
        m.tip = turn == 0 && m.turn == 0 ? t : tip * scale;
    }
    return m;
}

QJsonObject Mark::json() const {
    QJsonObject o{{"kind", name(kind)}, {"line", line.name(QColor::HexArgb)}, {"width", width}};
    const auto  put = [&](const char* key, const QJsonValue& v, bool worth) { if (worth) o[QLatin1String(key)] = v; };
    put("points", write(points), !points.isEmpty());
    if (!rects.isEmpty()) {
        QJsonArray all;
        for (const auto& r : rects)
            all << write(r);
        o["rects"] = all;
    }
    put("box", write(box), boxed(kind));
    put("turn", turn, turn != 0);
    put("fill", fill.name(QColor::HexArgb), fill.alpha() > 0);
    put("opacity", opacity, opacity < 1);
    put("dash", dash, dash != 0);
    put("ends", ends, kind == Arrow);
    put("shadow", true, shadow);
    put("text", text, !text.isEmpty());
    put("sign", sign, !sign.isEmpty());
    if (wordy(kind) || kind == Step || kind == Length || kind == Angle) {
        o["font"] = font;
        o["size"] = size;
        put("bold", true, bold);
        put("italic", true, italic);
        put("align", align, align != 0);
    }
    put("corners", corners, kind == Polygon || kind == Star || kind == Step);
    put("power", power, kind == Loupe || kind == Star);
    put("tip", QJsonArray{tip.x(), tip.y()}, kind == Speech);
    put("author", author, !author.isEmpty());
    put("when", when.toString(Qt::ISODate), when.isValid());
    put("group", QString::number(group), group != 0);
    return o;
}
Mark Mark::read(const QJsonObject& o) {
    Mark m;
    m.kind = kindOf(o["kind"].toString());
    if (m.kind == KINDS)
        return m;
    const auto number = [&](const char* key, double usual, double least, double most) { const double v = o[QLatin1String(key)].toDouble(usual); return std::isfinite(v) ? std::clamp(v, least, most) : usual; };
    const auto colour = [&](const char* key, const QColor& usual) { const QColor c(o[QLatin1String(key)].toString()); return c.isValid() ? c : usual; };
    m.points = readPoints(o["points"]);
    for (const auto& r : o["rects"].toArray())
        m.rects << readRect(r);
    m.box     = readRect(o["box"]);
    m.turn    = number("turn", 0, -360, 360);
    m.line    = colour("line", m.line);
    m.fill    = colour("fill", Qt::transparent);
    m.width   = number("width", 3, 0, 5000);
    m.opacity = number("opacity", 1, 0, 1);
    m.dash    = int(number("dash", 0, 0, 2));
    m.ends    = int(number("ends", 1, 0, 3));
    m.shadow  = o["shadow"].toBool();
    m.text    = o["text"].toString().left(100000);
    m.sign    = o["sign"].toString().left(200);
    m.font    = o["font"].toString(m.font).left(200);
    m.size    = number("size", 16, 0.5, 20000);
    m.bold    = o["bold"].toBool();
    m.italic  = o["italic"].toBool();
    m.align   = int(number("align", 0, 0, 2));
    m.corners = int(number("corners", 6, m.kind == Step ? 0 : 3, m.kind == Step ? 9999 : 24));
    m.power   = number("power", m.kind == Star ? 0.45 : 2, 0.05, 8);
    m.tip     = {sane(o["tip"].toArray().at(0).toDouble()), sane(o["tip"].toArray().at(1).toDouble())};
    m.author  = o["author"].toString().left(500);
    m.when    = QDateTime::fromString(o["when"].toString(), Qt::ISODate);
    m.group   = o["group"].toString().toULongLong();
    const int needs = m.kind == Pen || m.kind == Marker ? 1 : m.kind == Line || m.kind == Arrow || m.kind == Length ? 2 : m.kind == Angle ? 3 : 0;
    if (m.points.size() < needs || (onWords(m.kind) && m.rects.isEmpty()) || (boxed(m.kind) && (m.box.width() <= 0 || m.box.height() <= 0)))
        m.kind = KINDS;
    return m;
}
