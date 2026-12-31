#include "Smooth.hpp"

#include <algorithm>
#include <cmath>

namespace {
    double length(const QPointF& p) { return std::hypot(p.x(), p.y()); }
    double away(const QPointF& p, const QPointF& a, const QPointF& b) { // from the piece of line a-b
        const QPointF s = b - a;
        const double  l = QPointF::dotProduct(s, s), t = l > 0 ? std::clamp(QPointF::dotProduct(p - a, s) / l, 0., 1.) : 0;
        return length(p - a - s * t);
    }
    void keep(const QPolygonF& p, int a, int b, double most, QList<bool>& kept) { // Ramer, Douglas and Peucker
        QList<std::pair<int, int>> open{{a, b}};
        while (!open.isEmpty()) {
            const auto [i, j] = open.takeLast();
            double far = most;
            int    at  = -1;
            for (int k = i + 1; k < j; ++k)
                if (const double d = away(p[k], p[i], p[j]); d > far) {
                    far = d;
                    at  = k;
                }
            if (at < 0)
                continue;
            kept[at] = true;
            open << std::pair{i, at} << std::pair{at, j};
        }
    }
    double lengthOf(const QPolygonF& p) {
        double all = 0;
        for (int i = 1; i < p.size(); ++i)
            all += length(p[i] - p[i - 1]);
        return all;
    }
}

QPolygonF Smooth::calm(const QPolygonF& drawn, double tremble) {
    QPolygonF p;
    for (const auto& q : drawn)
        if (p.isEmpty() || length(q - p.last()) > tremble * 0.05)
            p << q;
    if (p.size() < 3)
        return p;
    // Twice the mean of three neighbours (1 2 1)/4 takes out what goes to and fro from one point to the next, and leaves both ends.
    for (int round = 0; round < 2; ++round) {
        auto q = p;
        for (int i = 1; i + 1 < p.size(); ++i)
            q[i] = (p[i - 1] + 2 * p[i] + p[i + 1]) / 4;
        p = q;
    }
    QList<bool> kept(p.size(), false);
    kept.first() = kept.last() = true;
    keep(p, 0, int(p.size()) - 1, tremble * 0.12, kept);
    QPolygonF out;
    for (int i = 0; i < p.size(); ++i)
        if (kept[i])
            out << p[i];
    return out;
}

QPainterPath Smooth::curve(const QPolygonF& p) {
    QPainterPath path;
    if (p.isEmpty())
        return path;
    path.moveTo(p[0]);
    if (p.size() == 1) {
        path.lineTo(p[0] + QPointF(0.01, 0));                    // a dot has round ends as well
        return path;
    }
    for (int i = 0; i + 1 < p.size(); ++i) {
        const QPointF a = p[std::max(0, i - 1)], b = p[i], c = p[i + 1], d = p[std::min(int(p.size()) - 1, i + 2)];
        // Knots t += |chord|^(1/2): such a curve makes no loops and no corners between close points.
        const double ab = std::sqrt(std::max(1e-9, length(b - a))), bc = std::sqrt(std::max(1e-9, length(c - b))), cd = std::sqrt(std::max(1e-9, length(d - c)));
        QPointF      m = b == a ? c - b : (b - a) / ab - (c - a) / (ab + bc) + (c - b) / bc, n = d == c ? c - b : (c - b) / bc - (d - b) / (bc + cd) + (d - c) / cd;
        if (b != a)
            m *= bc;
        if (d != c)
            n *= bc;
        path.cubicTo(b + m / 3, c - n / 3, c);
    }
    return path;
}

QPainterPath Smooth::ribbon(const QPolygonF& drawn, double width) {
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    if (drawn.isEmpty())
        return path;
    // How wide at a point: w = width · (0.45 + 0.9 / (1 + v/v0)), v the way to the next point, itself smoothed.
    QList<double> wide;
    double        speed = drawn.size() > 1 ? length(drawn[1] - drawn[0]) : 0;
    const double  usual = std::max(width * 1.6, 1e-6);
    for (int i = 0; i < drawn.size(); ++i) {
        const double now = i ? length(drawn[i] - drawn[i - 1]) : speed;
        speed += (now - speed) * 0.25;
        wide << width * (0.45 + 0.9 / (1 + speed / usual));
    }
    if (drawn.size() == 1) {
        path.addEllipse(drawn[0], wide[0] / 2, wide[0] / 2);
        return path;
    }
    QPolygonF p = drawn;
    for (int round = 0; round < 2; ++round) {
        auto q = p;
        for (int i = 1; i + 1 < p.size(); ++i)
            q[i] = (p[i - 1] + 2 * p[i] + p[i + 1]) / 4;
        p = q;
    }
    const auto spine = curve(p);
    QPolygonF  left, right;
    const int  steps = std::max(2, int((p.size() - 1) * 6));
    // Bezier piece k goes from point k to k + 1, so t of the whole is easy to tell from the pieces.
    for (int s = 0; s <= steps; ++s) {
        const double at = double(s) / steps * double(p.size() - 1);
        const int    k  = std::min(int(at), int(p.size()) - 2);
        const double t = at - k, u = 1 - t;
        const QPointF b0 = spine.elementAt(3 * k), b1 = spine.elementAt(3 * k + 1), b2 = spine.elementAt(3 * k + 2), b3 = spine.elementAt(3 * k + 3);
        const QPointF q = b0 * u * u * u + b1 * 3 * u * u * t + b2 * 3 * u * t * t + b3 * t * t * t;
        QPointF       d = (b1 - b0) * u * u + (b2 - b1) * 2 * u * t + (b3 - b2) * t * t;
        if (length(d) < 1e-9)
            d = b3 - b0;
        const double  l = std::max(1e-9, length(d)), half = (wide[k] * u + wide[k + 1] * t) / 2;
        const QPointF side(-d.y() / l * half, d.x() / l * half);
        left << q + side;
        right << q - side;
    }
    std::reverse(right.begin(), right.end());
    path.addPolygon(left + right);
    path.closeSubpath();
    path.addEllipse(p.first(), wide.first() / 2, wide.first() / 2);
    path.addEllipse(p.last(), wide.last() / 2, wide.last() / 2);
    return path;
}

Smooth::Shape Smooth::guess(const QPolygonF& drawn) {
    if (drawn.size() < 3)
        return {};
    const double  whole = lengthOf(drawn), chord = length(drawn.last() - drawn.first());
    const QRectF  box  = drawn.boundingRect();
    if (whole < 1e-6)
        return {};
    if (chord > 0.95 * whole) {
        double far = 0;
        for (const auto& p : drawn)
            far = std::max(far, away(p, drawn.first(), drawn.last()));
        if (far < 0.05 * chord)
            return {"line", box, QPolygonF{drawn.first(), drawn.last()}};
    }
    if (chord > 0.22 * whole)
        return {};                                               // open: a line of its own kind
    // An oval: every point as far from the middle as the oval is there.
    const QPointF c = box.center();
    double        off = 0;
    for (const auto& p : drawn)
        off += std::abs(std::hypot((p.x() - c.x()) / std::max(1e-6, box.width() / 2), (p.y() - c.y()) / std::max(1e-6, box.height() / 2)) - 1);
    off /= double(drawn.size());
    // Corners: what is left of the closed line when everything within a twentieth of its length is one straight side.
    QList<bool> kept(drawn.size(), false);
    int         far = 0;
    for (int i = 0; i < drawn.size(); ++i)
        if (length(drawn[i] - drawn[0]) > length(drawn[far] - drawn[0]))
            far = i;
    kept[0] = kept[far] = true;
    keep(drawn, 0, far, 0.045 * whole, kept);
    keep(drawn, far, int(drawn.size()) - 1, 0.045 * whole, kept);
    QPolygonF corners;
    for (int i = 0; i < drawn.size(); ++i)
        if (kept[i] && (corners.isEmpty() || length(drawn[i] - corners.last()) > 0.06 * whole))
            corners << drawn[i];
    while (corners.size() > 3 && length(corners.last() - corners.first()) < 0.12 * whole)
        corners.removeLast();
    // The point where the hand began need not be a corner.
    for (int i = 0; corners.size() > 3 && i < corners.size(); ++i) {
        const auto& a = corners[(i + corners.size() - 1) % corners.size()];
        const auto& b = corners[(i + 1) % corners.size()];
        if (away(corners[i], a, b) < 0.03 * whole)
            corners.remove(i--);
    }
    if (off < 0.07 || (off < 0.11 && corners.size() > 4))
        return {"oval", box, {}};
    if (corners.size() == 4) {
        bool straight = true;                                    // all sides along the edges of the page
        for (int i = 0; i < 4; ++i) {
            const QPointF s = corners[(i + 1) % 4] - corners[i];
            straight &= std::min(std::abs(s.x()), std::abs(s.y())) < 0.2 * length(s);
        }
        return straight ? Shape{"rect", box, {}} : Shape{"polygon", box, corners};
    }
    if (corners.size() == 3 || corners.size() == 5 || corners.size() == 6)
        return {"polygon", box, corners};
    return {};
}
