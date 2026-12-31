#include "Recipe.hpp"
#include "Develop.hpp"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {
    QPolygonF corners(const QVariantMap& how) {
        const auto all = how.value("corners").toList();
        QPolygonF  p;
        for (qsizetype i = 0; i + 1 < all.size() && p.size() < 4; i += 2)
            p << QPointF(all[i].toDouble(), all[i + 1].toDouble());
        return p.size() == 4 ? p : QPolygonF();
    }
    // As the picture may have been scaled since the corners were set, they are parts of its width and height.
    QPolygonF corners(const QVariantMap& how, const QSizeF& size) { return QTransform::fromScale(size.width(), size.height()).map(corners(how)); }
    QSize     wanted(const QVariantMap& how) { return {std::clamp(how.value("width").toInt(), 1, 32000), std::clamp(how.value("height").toInt(), 1, 32000)}; }
}

void Recipe::add(const Step& s) {
    if (!steps.isEmpty() && steps.last().what == s.what) {
        auto& last = steps.last();
        if (s.what == "light") {
            last = s;
            if (Develop::Light::read(s.how).plain())
                steps.removeLast();
            return;
        }
        if (s.what == "turn") {
            const int q = (last.how["quarters"].toInt() + s.how["quarters"].toInt()) % 4;
            if (q == 0)
                steps.removeLast();
            else
                last.how["quarters"] = q;
            return;
        }
        if ((s.what == "mirror" && last.how == s.how) || s.what == "invert") {
            steps.removeLast();
            return;
        }
        if (s.what == "scale" || s.what == "resolution") {     // from the larger one, so nothing is lost twice
            last = s;
            return;
        }
    }
    if (s.what == "light" && Develop::Light::read(s.how).plain())
        return;
    steps << s;
}

QString Recipe::title() const {
    static const QHash<QString, QString> names{{"turn", "Rotate"}, {"mirror", "Flip"}, {"take", "Crop"}, {"scale", "Resize"}, {"light", "Adjust Color"}, {"blur", "Blur"}, {"pixelate", "Pixelate"}, {"invert", "Invert Colors"},
                                               {"erase", "Erase"}, {"ground", "Remove Background"}, {"cut", "Crop to Shape"}, {"resolution", "Resolution"}};
    return steps.isEmpty() ? QString() : names.value(steps.last().what, "Edit");
}

QByteArray Recipe::key() const { return steps.isEmpty() ? QByteArray() : QCryptographicHash::hash(QJsonDocument(json()).toJson(QJsonDocument::Compact), QCryptographicHash::Sha1).toHex(); }

QPainterPath Recipe::shape(const QVariantMap& how, const QSizeF& size) {
    QPolygonF  p;
    const auto all = how.value("points").toList();
    for (qsizetype i = 0; i + 1 < all.size(); i += 2)
        p << QPointF(all[i].toDouble() * size.width(), all[i + 1].toDouble() * size.height());
    QPainterPath path;
    if (p.size() < 2)
        return path;
    const auto kind = how.value("kind").toString();
    if (kind == "oval")
        path.addEllipse(QRectF(p[0], p[1]).normalized());
    else if (kind == "lasso") {
        path.addPolygon(p);
        path.closeSubpath();
        path.setFillRule(Qt::WindingFill);
    } else
        path.addRect(QRectF(p[0], p[1]).normalized());
    return path;
}

QImage Recipe::mask(const QImage& image, const QVariantMap& how) {
    QImage m;
    if (how.contains("seed")) {
        const auto s = how["seed"].toList();
        m = Develop::alike(image, QPoint(std::clamp(int(s.value(0).toDouble() * image.width()), 0, image.width() - 1), std::clamp(int(s.value(1).toDouble() * image.height()), 0, image.height() - 1)), how.value("tolerance", 0.05).toDouble(), how.value("joined", true).toBool());
    } else if (how.value("kind").toString() == "ground")
        m = Develop::background(image, how.value("tolerance", 0.05).toDouble());
    else
        m = Develop::maskOf(image.size(), shape(how, image.size()));
    return how.value("opposite").toBool() ? Develop::opposite(m) : m;
}

QImage Recipe::run(const QImage& image, const Step& s, const std::function<bool()>& stop) {
    const auto& how = s.how;
    if (image.isNull())
        return image;
    if (s.what == "turn") return Develop::turned(image, how["quarters"].toInt());
    if (s.what == "mirror") return Develop::mirrored(image, how["upsideDown"].toBool());
    if (s.what == "take") return Develop::taken(image, corners(how, image.size()), wanted(how), stop);
    if (s.what == "scale" || s.what == "resolution") {
        auto         out = s.what == "scale" ? Develop::scaled(image, wanted(how), stop) : image;
        const double dpi = how["dpi"].toDouble();
        if (!out.isNull() && dpi > 0) {
            out.setDotsPerMeterX(int(std::lround(std::clamp(dpi, 1., 20000.) / 0.0254)));
            out.setDotsPerMeterY(out.dotsPerMeterX());
        }
        return out;
    }
    if (s.what == "light") return Develop::lit(image, Develop::Light::read(how), stop);
    // Lengths of a blur are parts of the picture's longer side: a small preview looks like the large picture.
    const double side = std::max(image.width(), image.height());
    if (s.what == "blur") return Develop::blurred(image, shape(how, image.size()), std::clamp(how.value("radius", 0.02).toDouble(), 0.0005, 0.2) * side);
    if (s.what == "pixelate") return Develop::pixelated(image, shape(how, image.size()), int(std::ceil(std::clamp(how.value("size", 0.02).toDouble(), 0.0005, 0.3) * side)));
    if (s.what == "invert") return Develop::inverted(image);
    if (s.what == "erase") return Develop::erased(image, mask(image, how));
    if (s.what == "ground") return Develop::erased(image, Develop::background(image, how.value("tolerance", 0.05).toDouble()));
    if (s.what == "cut") return Develop::cut(image, mask(image, how));
    return image;
}
QImage Recipe::run(const QImage& original, const std::function<bool()>& stop) const {
    QImage now = original;
    for (const auto& s : steps) {
        if (stop && stop())
            return {};
        now = run(now, s, stop);
    }
    return now;
}

Step Recipe::at(Step s, double scale) {
    if (scale != 1 && (s.what == "take" || s.what == "scale"))
        for (const auto* side : {"width", "height"}) s.how[side] = std::max(1, int(std::ceil(s.how[side].toInt() * scale - 1e-6)));
    return s;
}
double Recipe::dpi() const {
    double d = 0;
    for (const auto& s : steps) if (s.how["dpi"].toDouble() > 0) d = std::clamp(s.how["dpi"].toDouble(), 1., 20000.);
    return d;
}

QSizeF Recipe::size(const QSizeF& was, const Step& s) {
    if (s.what == "turn" && s.how["quarters"].toInt() % 2)
        return was.transposed();
    if (s.what == "take" || s.what == "scale")
        return wanted(s.how);
    return was;                                                // "cut" is asked from its picture
}
QSizeF Recipe::size(const QSizeF& original) const {
    auto now = original;
    for (const auto& s : steps)
        now = size(now, s);
    return now;
}

QTransform Recipe::way(const QSizeF& was, const Step& s) {
    const double w = was.width(), h = was.height();
    if (s.what == "turn")
        switch (((s.how["quarters"].toInt() % 4) + 4) % 4) {
            case 1: return QTransform(0, 1, -1, 0, h, 0);
            case 2: return QTransform(-1, 0, 0, -1, w, h);
            case 3: return QTransform(0, -1, 1, 0, 0, w);
            default: return {};
        }
    if (s.what == "mirror")
        return s.how["upsideDown"].toBool() ? QTransform(1, 0, 0, -1, 0, h) : QTransform(-1, 0, 0, 1, w, 0);
    if (s.what == "scale")
        return QTransform::fromScale(wanted(s.how).width() / w, wanted(s.how).height() / h);
    if (s.what == "take") {
        QTransform way;
        const auto to = wanted(s.how);
        if (QTransform::quadToQuad(corners(s.how, was), QPolygonF{{0, 0}, {double(to.width()), 0}, {double(to.width()), double(to.height())}, {0, double(to.height())}}, way))
            return way;
    }
    return {};
}

QJsonArray Recipe::json() const {
    QJsonArray a;
    for (const auto& s : steps)
        a << QJsonObject{{"what", s.what}, {"how", QJsonObject::fromVariantMap(s.how)}};
    return a;
}
Recipe Recipe::read(const QJsonArray& a) {
    static const QSet<QString> known{"turn", "mirror", "take", "scale", "light", "blur", "pixelate", "invert", "erase", "ground", "cut", "resolution"};
    Recipe r;
    for (const auto& v : a) {
        const auto what = v.toObject()["what"].toString();
        if (!known.contains(what))
            return {};
        r.steps << Step{what, v.toObject()["how"].toObject().toVariantMap()};
    }
    return r;
}
