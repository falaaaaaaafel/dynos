#include "Film.hpp"

#include <algorithm>
#include <cmath>

double Film::length() const { return start(int(pieces.size())); }
double Film::start(int piece) const {
    double t = 0;
    for (int i = 0; i < piece && i < pieces.size(); ++i)
        t += pieces[i].length();
    return t;
}
Film::Place Film::at(double film) const {
    double t = std::max(film, 0.);
    for (int i = 0; i < pieces.size(); ++i) {
        const auto& p = pieces[i];
        if (t < p.length() || i == pieces.size() - 1)
            return {i, p.from + std::min(t, p.length()) * p.speed};
        t -= p.length();
    }
    return {};
}
double Film::where(const Place& p) const { return p.piece < 0 || p.piece >= pieces.size() ? 0 : start(p.piece) + (p.source - pieces[p.piece].from) / pieces[p.piece].speed; }

// A title belongs to the picture that it was put on. Where that has gone, the title has gone too.
void Film::follow(const Film& before) {
    const auto again = [&](double film, bool end) -> double {
        const auto  was = before.at(film);
        const auto& of  = before.pieces[was.piece];
        double      best = -1, least = 1e9;
        for (int i = 0; i < pieces.size(); ++i)
            if (const auto& p = pieces[i]; p.source == of.source && was.source >= p.from - 1e-6 && was.source <= p.to + 1e-6) {
                const double t = where({i, was.source});
                if (std::abs(t - film) < least)
                    best = t, least = std::abs(t - film);
            }
        if (best < 0)                                          // cut away: the nearest cut that is still there
            for (int i = 0; i < pieces.size(); ++i)
                if (const auto& p = pieces[i]; p.source == of.source)
                    if (const double off = end ? was.source - p.to : p.from - was.source; off >= 0 && off < least)
                        best = end ? start(i) + p.length() : start(i), least = off;
        return best;
    };
    const auto keep = [&](auto& all) {
        for (auto it = all.begin(); it != all.end();) {
            const double a = again(it->from, false), b = again(it->to, true);
            if (a < 0 || b < 0 || b - a < LEAST) {
                it = all.erase(it);
                continue;
            }
            it->from = a, it->to = b;
            ++it;
        }
    };
    keep(titles);
    keep(patches);
}

bool Film::split(double film) {
    const auto p = at(film);
    if (p.piece < 0 || p.source - pieces[p.piece].from < LEAST || pieces[p.piece].to - p.source < LEAST)
        return false;
    Piece rest = pieces[p.piece];
    pieces[p.piece].to = rest.from = p.source;
    pieces[p.piece].fadeOut = rest.fadeIn = 0;                 // a fade stays at the end that it had
    pieces.insert(p.piece + 1, rest);
    return true;
}
bool Film::remove(int piece) {
    if (pieces.size() < 2 || piece < 0 || piece >= pieces.size())
        return false;
    const Film before = *this;
    pieces.removeAt(piece);
    follow(before);
    return true;
}
bool Film::removeRange(double from, double to) {
    from = std::max(from, 0.), to = std::min(to, length());
    if (to - from < LEAST || (from < LEAST && to > length() - LEAST))
        return false;
    const Film before = *this;
    split(from);
    split(to);
    for (int i = int(pieces.size()) - 1; i >= 0; --i)
        if (const double a = start(i), b = a + pieces[i].length(); a > from - LEAST && b < to + LEAST && pieces.size() > 1)
            pieces.removeAt(i);
    follow(before);
    return pieces != before.pieces;
}
bool Film::keepRange(double from, double to) {
    const double all = length();
    if (to - from < LEAST)
        return false;
    const bool tail = to < all - LEAST && removeRange(to, all), head = from > LEAST && removeRange(0, from);
    return tail || head;
}
bool Film::move(int piece, int to) {
    if (piece == to || piece < 0 || to < 0 || piece >= pieces.size() || to >= pieces.size())
        return false;
    const Film before = *this;
    pieces.move(piece, to);
    follow(before);
    return true;
}
bool Film::trim(int piece, double from, double to, double most) {
    if (piece < 0 || piece >= pieces.size())
        return false;
    const Film before = *this;
    auto&      p = pieces[piece];
    p.from = std::clamp(from, 0., std::max(0., most - LEAST));
    p.to   = std::clamp(to, p.from + LEAST, std::max(most, p.from + LEAST));
    if (p == before.pieces[piece])
        return false;
    follow(before);
    return true;
}
bool Film::insert(int at, const Piece& piece) {
    if (piece.source.isEmpty() || piece.to - piece.from < LEAST)
        return false;
    const Film before = *this;
    pieces.insert(std::clamp<qsizetype>(at, 0, pieces.size()), piece);
    if (!before.pieces.isEmpty())
        follow(before);
    return true;
}
bool Film::set(int piece, const QString& what, double value) {
    if (piece < 0 || piece >= pieces.size() || !std::isfinite(value))
        return false;
    const Film before = *this;
    auto&      p = pieces[piece];
    if (what == "speed")
        p.speed = std::clamp(value, 0.25, 4.);
    else if (what == "volume")
        p.volume = std::clamp(value, 0., 4.);
    else if (what == "fadeIn")
        p.fadeIn = std::clamp(value, 0., p.length() / 2);
    else if (what == "fadeOut")
        p.fadeOut = std::clamp(value, 0., p.length() / 2);
    if (p == before.pieces[piece])
        return false;
    p.fadeIn = std::min(p.fadeIn, p.length() / 2), p.fadeOut = std::min(p.fadeOut, p.length() / 2);
    follow(before);
    return true;
}
void Film::rotate(int by) {
    by = ((by % 360) + 360) % 360 / 90 * 90;
    for (int n = 0; n < by; n += 90) {                         // clockwise: (x, y) goes to (1 − y, x)
        const auto round = [](const QRectF& r) { return QRectF(1 - r.y() - r.height(), r.x(), r.height(), r.width()); };
        crop = round(crop);
        for (auto& p : patches)
            p.where = round(p.where);
        for (auto& t : titles)
            t.at = {1 - t.at.y(), t.at.x()};
        std::swap(mirror, upside);
    }
    turn = (turn + by) % 360;
}

void Film::flip(bool sideways) {
    const auto over = [&](const QRectF& r) { return sideways ? QRectF(1 - r.x() - r.width(), r.y(), r.width(), r.height()) : QRectF(r.x(), 1 - r.y() - r.height(), r.width(), r.height()); };
    (sideways ? mirror : upside) ^= true;
    crop = over(crop);
    for (auto& p : patches)
        p.where = over(p.where);
}

QString Film::edl() const {
    QStringList parts{"!no_chapters"};
    for (const auto& p : pieces)                               // a name with its length in front needs no other care
        parts << QStringLiteral("%%1%%2,%3,%4").arg(QString::number(p.source.toUtf8().size()), p.source, QString::number(p.from, 'f', 6), QString::number(p.to - p.from, 'f', 6));
    return "edl://" + parts.join(';');
}

namespace {
    QVariantList four(const QRectF& r) { return {r.x(), r.y(), r.width(), r.height()}; }
    QRectF       box(const QVariant& v, const QRectF& otherwise) {
        const auto l = v.toList();
        if (l.size() != 4)
            return otherwise;
        const double x = std::clamp(l[0].toDouble(), 0., 0.98), y = std::clamp(l[1].toDouble(), 0., 0.98);
        return {x, y, std::clamp(l[2].toDouble(), 0.02, 1 - x), std::clamp(l[3].toDouble(), 0.02, 1 - y)};
    }
}

QVariantMap Film::toMap() const {
    QVariantList p, t, b;
    double       at = 0;
    for (const auto& x : pieces) {
        p << QVariantMap{{"source", x.source}, {"from", x.from}, {"to", x.to}, {"speed", x.speed}, {"volume", x.volume}, {"fadeIn", x.fadeIn}, {"fadeOut", x.fadeOut}, {"start", at}, {"length", x.length()}};
        at += x.length();
    }
    for (const auto& x : titles)
        t << QVariantMap{{"text", x.text}, {"from", x.from}, {"to", x.to}, {"x", x.at.x()}, {"y", x.at.y()}, {"size", x.size}, {"colour", x.colour}, {"shade", x.shade}};
    for (const auto& x : patches)
        b << QVariantMap{{"where", four(x.where)}, {"from", x.from}, {"to", x.to}};
    return {{"pieces", p}, {"turn", turn}, {"mirror", mirror}, {"upside", upside}, {"crop", four(crop)}, {"cropped", cropped()}, {"silent", silent}, {"sound", sound}, {"soundAt", soundAt}, {"titles", t}, {"patches", b}, {"length", at}};
}
Film Film::fromMap(const QVariantMap& m) {
    Film f;
    for (const auto& v : m["pieces"].toList()) {
        const auto x = v.toMap();
        Piece      p{x["source"].toString(), std::max(0., x["from"].toDouble()), x["to"].toDouble(), std::clamp(x.value("speed", 1).toDouble(), 0.25, 4.), std::clamp(x.value("volume", 1).toDouble(), 0., 4.), std::max(0., x["fadeIn"].toDouble()), std::max(0., x["fadeOut"].toDouble())};
        if (!p.source.isEmpty() && p.to - p.from >= LEAST)
            f.pieces << p;
    }
    f.turn = ((m["turn"].toInt() % 360) + 360) % 360 / 90 * 90;
    f.mirror = m["mirror"].toBool(), f.upside = m["upside"].toBool();
    f.crop = box(m["crop"], {0, 0, 1, 1});
    f.silent = m["silent"].toBool(), f.sound = m["sound"].toString(), f.soundAt = std::max(0., m["soundAt"].toDouble());
    for (const auto& v : m["titles"].toList())
        if (const auto x = v.toMap(); !x["text"].toString().trimmed().isEmpty() && x["to"].toDouble() > x["from"].toDouble())
            f.titles << Title{x["text"].toString(), std::max(0., x["from"].toDouble()), x["to"].toDouble(), {std::clamp(x.value("x", 0.5).toDouble(), 0., 1.), std::clamp(x.value("y", 0.85).toDouble(), 0., 1.)}, std::clamp(x.value("size", 0.07).toDouble(), 0.02, 0.4), x.value("colour", "#ffffff").toString(), x.value("shade", true).toBool()};
    for (const auto& v : m["patches"].toList())
        if (const auto x = v.toMap(); x["to"].toDouble() > x["from"].toDouble())
            f.patches << Patch{box(x["where"], {0.35, 0.35, 0.3, 0.3}), std::max(0., x["from"].toDouble()), x["to"].toDouble()};
    return f;
}
Film Film::of(const QString& path, double length) {
    Film f;
    f.pieces << Piece{path, 0, length};
    return f;
}
