#include "Bench.hpp"
#include "core/Draw.hpp"
#include "core/Smooth.hpp"

#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeData>
#include <algorithm>
#include <cmath>

namespace {
    const QString OURS = "application/x-dynos-prism-marks";
    double   length(const QPointF& p) { return std::hypot(p.x(), p.y()); }
    QString  neat(double v, int most = 1) { auto s = QString::number(v, 'f', most); if (s.contains('.')) { while (s.endsWith('0')) s.chop(1); if (s.endsWith('.')) s.chop(1); } return s == "-0" ? "0" : s; }
    QVariantMap rect(const QRectF& r) { return {{"x", r.x()}, {"y", r.y()}, {"width", r.width()}, {"height", r.height()}}; }

    // How a tool begins. Colours are those of paper and ink, not of the desktop: a mark looks the same for everybody.
    QVariantMap usual(const QString& tool) {
        QVariantMap s{{"line", QColor("#e5332a")}, {"fill", QColor(Qt::transparent)}, {"width", 2.5}, {"opacity", 1.}, {"dash", 0}, {"ends", 1}, {"shadow", false}, {"font", "Inter"}, {"size", 16.}, {"bold", false}, {"italic", false}, {"align", 0}, {"corners", 6}, {"power", 2.}, {"sign", ""}};
        const auto set = [&](std::initializer_list<std::pair<const char*, QVariant>> all) { for (const auto& [k, v] : all) s[QLatin1String(k)] = v; };
        if (tool == "pen" || tool == "sketch") set({{"line", QColor("#1d1d1f")}, {"width", 2.}});
        else if (tool == "marker") set({{"line", QColor("#ffe14d")}, {"width", 14.}});
        else if (tool == "highlight") set({{"line", QColor("#ffe14d")}});
        else if (tool == "underline") set({{"line", QColor("#1f6fd6")}});
        else if (tool == "strike") set({{"line", QColor("#e5332a")}});
        else if (tool == "text") set({{"line", QColor("#1d1d1f")}});
        else if (tool == "note") set({{"line", QColor("#ffd60a")}});
        else if (tool == "star") set({{"corners", 5}, {"power", 0.5}});
        else if (tool == "speech") set({{"line", QColor("#1d1d1f")}, {"fill", QColor("#ffffff")}, {"width", 1.5}});
        else if (tool == "loupe") set({{"line", QColor("#ffffff")}, {"width", 3.}, {"shadow", true}});
        else if (tool == "spot") set({{"sign", "oval"}});
        else if (tool == "stamp") set({{"line", QColor("#1c7a3e")}, {"size", 20.}, {"bold", true}, {"align", 1}, {"sign", "approved"}});
        else if (tool == "step") set({{"size", 14.}});
        else if (tool == "tick") set({{"line", QColor("#1d1d1f")}, {"sign", "tick"}});
        else if (tool == "sign") set({{"line", QColor("#14213d")}});
        else if (tool == "length" || tool == "angle") set({{"line", QColor("#1f6fd6")}, {"width", 1.5}, {"size", 11.}});
        return s;
    }
    void dress(Mark& m, const QVariantMap& s) {
        m.line    = s["line"].value<QColor>();
        m.fill    = s["fill"].value<QColor>();
        m.width   = s["width"].toDouble();
        m.opacity = s["opacity"].toDouble();
        m.dash    = s["dash"].toInt();
        m.ends    = s["ends"].toInt();
        m.shadow  = s["shadow"].toBool();
        m.font    = s["font"].toString();
        m.size    = s["size"].toDouble();
        m.bold    = s["bold"].toBool();
        m.italic  = s["italic"].toBool();
        m.align   = s["align"].toInt();
        m.corners = s["corners"].toInt();
        m.power   = s["power"].toDouble();
        m.sign    = s["sign"].toString();
    }
    QVariantMap styleOf(const Mark& m) {
        return {{"line", m.line}, {"fill", m.fill}, {"width", m.width}, {"opacity", m.opacity}, {"dash", m.dash}, {"ends", m.ends}, {"shadow", m.shadow}, {"font", m.font}, {"size", m.size}, {"bold", m.bold}, {"italic", m.italic}, {"align", m.align}, {"corners", m.corners}, {"power", m.power}, {"sign", m.sign}};
    }
    bool drawnAsBox(Mark::Kind k) { return Mark::boxed(k) && k != Mark::Note && k != Mark::Step && k != Mark::Tick && k != Mark::Stamp && k != Mark::Sign && k != Mark::Picture; }
    Mark fromSignature(const QVariantMap& s) {
        Mark m;
        m.kind  = Mark::Sign;
        m.width = s["wide"].toDouble();
        for (const auto& p : s["points"].toList()) m.points << p.toPointF();
        m.image = s["image"].value<QImage>();
        return m;
    }
    double shapeOf(const QVariantMap& s) { return std::clamp(s.value("ratio", 3.).toDouble(), 0.2, 20.); }
}

Bench::Bench(QObject* parent) : QObject(parent) {
    if (auto* c = QGuiApplication::clipboard()) connect(c, &QClipboard::dataChanged, this, &Bench::pasteChanged);
}
void Bench::setFolio(Folio* f) {
    if (m_folio == f)
        return;
    if (m_typing) endTyping();
    if (m_folio) m_folio->disconnect(this);
    m_folio = f;
    m_leaf  = 0;
    m_chosen.clear();
    m_act   = Nothing;
    m_text  = {};
    m_area  = {};
    m_per   = 0;
    if (f)
        connect(f, &Folio::changed, this, [this] {
            // After an undo something that was chosen may be gone, or lie elsewhere.
            if (m_act != Nothing || m_typing) return;
            const auto* l = m_folio->leaf(m_leaf);
            if (!l) m_chosen.clear();
            else m_chosen.removeIf([&](quint64 id) { return !l->mark(id); });
            begin(m_leaf);
            emit changed();
            emit styleChanged();
        });
    emit folioChanged();
    emit changed();
    emit textChanged();
    emit areaChanged();
    emit measureChanged();
}
void Bench::setTool(const QString& t) {
    if (m_typing) endTyping();
    if (m_act != Nothing) cancel();
    if (std::exchange(m_tool, t) == t)
        return;
    if (!t.isEmpty()) {
        letGo();
        if (!t.startsWith("area")) noText();
    }
    emit toolChanged();
    emit styleChanged();
}

// ---- how things look ------------------------------------------------------------------------------------------------------------------------
QVariantMap Bench::style() const {
    if (!m_chosen.isEmpty() && m_folio)
        if (const auto* l = m_folio->leaf(m_leaf))
            for (const auto& m : l->marks)
                if (m_chosen.contains(m.id)) return styleOf(m);
    const auto name = m_tool.isEmpty() ? QStringLiteral("text") : m_tool;
    return m_styles.contains(name) ? m_styles[name] : usual(name);
}
QVariantMap Bench::styles() const {
    QVariantMap all;
    for (auto it = m_styles.begin(); it != m_styles.end(); ++it) {
        auto s    = it.value();
        s["line"] = s["line"].value<QColor>().name(QColor::HexArgb);
        s["fill"] = s["fill"].value<QColor>().name(QColor::HexArgb);
        all[it.key()] = s;
    }
    return all;
}
void Bench::restyle(const QVariantMap& all) {
    for (auto it = all.begin(); it != all.end(); ++it) {
        auto       s   = usual(it.key());
        const auto was = it.value().toMap();
        for (auto k = was.begin(); k != was.end(); ++k)
            if (s.contains(k.key())) s[k.key()] = k.key() == "line" || k.key() == "fill" ? QVariant(QColor(k.value().toString())) : k.value();
        m_styles[it.key()] = s;
    }
    emit styleChanged();
}
void Bench::setStyle(const QString& what, const QVariant& value) {
    auto v = value;
    if (what == "line" || what == "fill") v = value.typeId() == QMetaType::QString ? QColor(value.toString()) : value.value<QColor>();
    const auto put = [&](const QString& name) { auto s = m_styles.contains(name) ? m_styles[name] : usual(name); s[what] = v; m_styles[name] = s; };
    if (!m_tool.isEmpty())
        put(m_tool);
    if (m_chosen.isEmpty() || !m_folio) {
        if (m_tool.isEmpty()) put("text");
        return emit styleChanged();
    }
    begin(m_leaf);
    for (const int i : picked()) {
        auto& m = m_hand[i];
        auto  s = styleOf(m);
        s[what] = v;
        const double size = m.size;
        dress(m, s);
        if (what == "size" && m.kind == Mark::Text) {          // a box that is as wide as its words stays that
            m.size = size;
            const bool tight = std::abs(Draw::wordSize(m, 0).width() + 2 * Draw::room(m) - m.box.width()) < size * 0.6;
            m.size = v.toDouble();
            if (tight) m.box.setWidth(Draw::wordSize(m, 0).width() + 2 * Draw::room(m));
        }
        if (what == "sign" && m.kind == Mark::Stamp)
            for (const auto& t : Draw::stamps()) if (t.id == v.toString()) { m.text = t.words; m.line = t.colour; }
        if (m_tool.isEmpty() && m.kind != Mark::Picture) put(Mark::name(m.kind)); // the next one looks the same
        m = Draw::fitted(m);
        told(m);
    }
    commit("Style", "style" + what);
    emit styleChanged();
    if (m_typing) emit editingChanged();
}
Mark Bench::fresh(Mark::Kind kind) const {
    Mark m;
    const auto name = m_tool == "sketch" ? m_tool : Mark::name(kind);
    dress(m, m_styles.contains(name) ? m_styles[name] : usual(name));
    m.kind = kind;
    m.id   = m_folio->nextMark();
    m.when = QDateTime::currentDateTime();
    m.author = m_author;
    // On a photograph of 4000 pixels a line of two pixels would be a hair: widths count in the thousandth part of a page.
    if (const auto* l = m_folio->leaf(m_leaf); l && l->picture()) {
        const double k = std::max(l->size.width(), l->size.height()) / 900;
        m.width *= k;
        m.size *= k;
    }
    return m;
}

// ---- the hand -------------------------------------------------------------------------------------------------------------------------------------
QTransform Bench::way() const {
    const auto* l = m_folio ? m_folio->leaf(m_leaf) : nullptr;
    return l ? l->shown() : QTransform();
}
void Bench::begin(quint64 leaf) {
    m_leaf = leaf;
    m_before.clear();
    if (const auto* l = m_folio ? m_folio->leaf(leaf) : nullptr) {
        const auto w = l->shown();
        for (const auto& m : l->marks) m_before << (w.isIdentity() ? m : m.mapped(w));
    }
    m_hand = m_before;
}
QList<int> Bench::picked() const {
    QList<int> all;
    for (int i = 0; i < m_hand.size(); ++i) if (m_chosen.contains(m_hand[i].id)) all << i;
    return all;
}
void Bench::show() {
    const auto  back = way().inverted();
    const auto* l    = m_folio->leaf(m_leaf);
    if (!l)
        return;
    QList<Mark> all;
    for (int i = 0; i < m_hand.size(); ++i) {
        const bool same = i < m_before.size() && i < l->marks.size() && l->marks[i].id == m_hand[i].id && !m_chosen.contains(m_hand[i].id) && m_typing != m_hand[i].id;
        auto       m    = same ? l->marks[i] : m_hand[i].mapped(back);
        if (m_typing == m.id) {                                // its words are in the line that is typed in
            m.text.clear();
            if (m.kind == Mark::Note) m.text = m_typed;
        }
        all << m;
    }
    if (m_drawing) all << m_new.mapped(back);
    m_folio->draft(m_leaf, all);
}
void Bench::commit(const QString& name, const QString& merge) {
    const auto  back = way().inverted();
    const auto* l    = m_folio->leaf(m_leaf);
    if (!l)
        return;
    QList<Mark> all;
    for (const auto& m : m_hand) {
        // What was not touched keeps its numbers to the last digit.
        const auto* old = l->mark(m.id);
        const auto  was = std::find_if(m_before.begin(), m_before.end(), [&](const Mark& b) { return b.id == m.id; });
        const bool  same = old && was != m_before.end() && was->json() == m.json() && was->image.cacheKey() == m.image.cacheKey();
        auto n = same ? *old : m.mapped(back);
        n.id = m.id;
        if (!same) n.when = QDateTime::currentDateTime();
        all << n;
    }
    m_folio->draw(name, m_leaf, all, merge);
    begin(m_leaf);
    emit changed();
}

QString Bench::kind() const {
    QString k;
    for (const int i : picked()) {
        const auto n = Mark::name(m_hand[i].kind);
        if (!k.isEmpty() && k != n) return {};
        k = n;
    }
    return k;
}
QVariantList Bench::handles() const {
    QVariantList all;
    const auto   p = picked();
    if (p.size() != 1 || m_typing)
        return all;
    const auto& m = m_hand[p[0]];
    const auto  h = m.handles(m_unit);
    for (int i = 0; i < h.size(); ++i) all << QVariantMap{{"x", h[i].x()}, {"y", h[i].y()}, {"shape", Mark::handleShape(m, i)}, {"index", i}};
    return all;
}
QVariantMap Bench::frame() const {
    const auto p = picked();
    if (p.isEmpty())
        return {};
    if (p.size() == 1) {
        const auto& m = m_hand[p[0]];
        auto        f = rect(Mark::boxed(m.kind) ? m.box : m.bounds());
        f["turn"]     = Mark::boxed(m.kind) ? m.turn : 0;
        f["line"]     = m.kind == Mark::Line || m.kind == Mark::Arrow || m.kind == Mark::Length || m.kind == Mark::Angle;
        return f;
    }
    QRectF all;
    for (const int i : p) all |= m_hand[i].bounds();
    auto f    = rect(all);
    f["turn"] = 0;
    return f;
}
QVariantMap Bench::band() const { return m_band.isNull() ? QVariantMap() : rect(m_band.normalized()); }

QVariantMap Bench::measure() const {
    if (m_per > 0)
        return {{"unit", m_measureUnit}, {"per", m_per}, {"known", true}};
    const auto* l = m_folio ? m_folio->leaf(m_leaf ? m_leaf : quint64(m_folio->currentLeaf())) : nullptr;
    if (l && !l->picture())
        return {{"unit", "mm"}, {"per", 25.4 / 72}, {"known", false}};
    if (l && l->source->info.dpi >= 30)
        return {{"unit", "mm"}, {"per", 25.4 / l->source->info.dpi}, {"known", false}};
    return {{"unit", "px"}, {"per", 1.}, {"known", false}};
}
void Bench::told(Mark& m) const {
    if (m.kind == Mark::Length && m.points.size() >= 2) {
        const auto   u = measure();
        const double v = length(m.points[1] - m.points[0]) * u["per"].toDouble();
        m.text = neat(v, v < 10 ? 2 : v < 1000 ? 1 : 0) + ' ' + u["unit"].toString();
    } else if (m.kind == Mark::Angle && m.points.size() >= 3) {
        const auto   a = m.points[0] - m.points[1], b = m.points[2] - m.points[1];
        const double v = std::abs(std::atan2(a.x() * b.y() - a.y() * b.x(), QPointF::dotProduct(a, b))) * 180 / M_PI;
        m.text = neat(v) + QStringLiteral("°");
    }
}
QString Bench::tellSize(const Mark& m) const {
    if (m.kind == Mark::Length || m.kind == Mark::Angle) return m.text;
    const auto   u = measure();
    const double k = u["per"].toDouble();
    const auto   n = [&](double v) { return neat(v * k, u["unit"] == "px" ? 0 : 1); };
    if (m.kind == Mark::Line || m.kind == Mark::Arrow) {
        const auto d = m.points[1] - m.points[0];
        return n(length(d)) + ' ' + u["unit"].toString() + ", " + neat(std::fmod(-std::atan2(d.y(), d.x()) * 180 / M_PI + 360, 360)) + QStringLiteral("°");
    }
    const auto b = Mark::boxed(m.kind) ? m.box : m.bounds();
    return n(b.width()) + QStringLiteral(" × ") + n(b.height()) + ' ' + u["unit"].toString();
}

// In line with the page and with its neighbours: edges and middles, each way by itself.
QPointF Bench::snapped(const QRectF& b, double unit, bool across, bool down) {
    m_guides.clear();
    const auto* l = m_folio->leaf(m_leaf);
    const QRectF page(QPointF(), l->seen());
    struct Best { double off = 1e9, at = 0, from = 0, to = 0; } x, y;
    const double near = 5 * unit;
    const auto   look = [&](Best& best, double mine, double theirs, double from, double to) { const double d = theirs - mine; if (std::abs(d) < near && std::abs(d) < std::abs(best.off) - 1e-9) best = {d, theirs, from, to}; };
    const auto   with = [&](const QRectF& o, bool isPage) {
        const double oy1 = isPage ? o.top() : std::min(o.top(), b.top()), oy2 = isPage ? o.bottom() : std::max(o.bottom(), b.bottom()), ox1 = isPage ? o.left() : std::min(o.left(), b.left()), ox2 = isPage ? o.right() : std::max(o.right(), b.right());
        for (const double t : {o.left(), o.center().x(), o.right()}) for (const double m : {b.left(), b.center().x(), b.right()}) if (across) look(x, m, t, oy1, oy2);
        for (const double t : {o.top(), o.center().y(), o.bottom()}) for (const double m : {b.top(), b.center().y(), b.bottom()}) if (down) look(y, m, t, ox1, ox2);
    };
    with(page, true);
    for (const auto& m : m_before)
        if (!m_chosen.contains(m.id) && !Mark::onWords(m.kind) && m.kind != Mark::Redact) with(m.bounds(), false);
    QPointF by;
    if (x.off < 1e8) { by.setX(x.off); m_guides << QVariantMap{{"x1", x.at}, {"y1", x.from}, {"x2", x.at}, {"y2", x.to}}; }
    if (y.off < 1e8) { by.setY(y.off); m_guides << QVariantMap{{"x1", y.from}, {"y1", y.at}, {"x2", y.to}, {"y2", y.at}}; }
    return by;
}

QString Bench::press(double leaf, double x, double y, double unit, int holds, int clicks) {
    const auto* l = m_folio ? m_folio->leaf(quint64(leaf)) : nullptr;
    if (!l)
        return {};
    if (m_typing) endTyping();
    const QPointF p(x, y);
    m_unit = unit;
    m_went = false;
    const bool shift = holds & Shift;
    if (m_act == Arming) {                                     // the second arm of an angle ends here
        m_new.points[2] = p;
        told(m_new);
        m_hand << m_new;
        m_chosen = {m_new.id};
        m_drawing = false;
        m_act = Nothing;
        commit("Measure");
        return "click";
    }
    const auto words = [&](bool begins) -> QString {
        const auto w = m_folio->words(quint64(leaf));
        if (!w || w->empty()) return {};
        const auto q = l->shown().inverted().map(p);
        if (!begins && !w->over(q)) return {};
        const int at = w->at(q);
        if (at < 0) return {};
        letGo();
        m_act = Wording;
        m_text.step = clicks;
        if (shift && m_text.from.leaf && clicks == 1) {
            setText(m_text.from, {quint64(leaf), at});
            return "words";
        }
        m_text.first = clicks >= 3 ? w->paragraph(at) : clicks == 2 ? w->word(at) : std::pair{at, at};
        setText({quint64(leaf), m_text.first.first}, {quint64(leaf), m_text.first.second});
        return "words";
    };

    if (m_tool.startsWith("area")) {
        if (!l->picture()) return {};
        const auto s = l->size;
        m_leaf = quint64(leaf);
        m_from = p;
        if (m_tool == "area-wand") {
            setArea({{"leaf", leaf}, {"seed", QVariantList{x / s.width(), y / s.height()}}, {"tolerance", m_area.value("tolerance", 0.06)}, {"joined", !(holds & Option)}});
            return "click";
        }
        m_act = Areaing;
        m_new.points = {p};
        return "draw";
    }
    if (m_tool.isEmpty()) {
        begin(m_leaf == quint64(leaf) ? m_leaf : quint64(leaf));
        if (const auto one = picked(); one.size() == 1 && m_leaf == quint64(leaf)) {
            const auto h = m_hand[one[0]].handles(unit);
            for (int i = int(h.size()) - 1; i >= 0; --i)
                if (length(h[i] - p) < 9 * unit) {
                    m_act    = Pulling;
                    m_handle = i;
                    m_from = m_last = p;
                    emit changed();
                    return "pull";
                }
        }
        for (int i = int(m_hand.size()) - 1; i >= 0; --i) {
            const auto& m = m_hand[i];
            if (!m.hit(p, 4 * unit, m_chosen.contains(m.id))) continue;
            noText();
            QSet<quint64> whole{m.id};
            if (m.group) for (const auto& o : m_hand) if (o.group == m.group) whole << o.id;
            if (shift) m_chosen.contains(m.id) ? void(m_chosen -= whole) : void(m_chosen |= whole);
            else if (!m_chosen.contains(m.id)) m_chosen = whole;
            emit changed();
            emit styleChanged();
            if (clicks == 2 && Mark::wordy(m.kind) && m.kind != Mark::Stamp) {
                startTyping(i, false);
                return "edit";
            }
            if (Mark::onWords(m.kind)) return "click";
            m_act  = Moving;
            m_from = m_last = p;
            return "move";
        }
        if (const auto w = words(false); !w.isEmpty()) return w;
        if (!shift) letGo();
        noText();
        if (holds & Command || (m_folio->pictures() && !m_hand.isEmpty() && holds & Option)) {
            m_act  = Banding;
            m_from = p;
            return "band";
        }
        return words(true);                                    // beside the words: from the nearest one on
    }

    const auto kind = m_tool == "sketch" ? Mark::Pen : Mark::kindOf(m_tool);
    if (kind == Mark::KINDS)
        return {};
    begin(quint64(leaf));
    m_chosen.clear();
    m_from = m_last = p;
    if (Mark::onWords(kind) || (kind == Mark::Redact && !(holds & Option)))
        if (const auto w = m_folio->words(quint64(leaf)); w && !w->empty() && (kind != Mark::Redact || w->over(l->shown().inverted().map(p))))
            if (const auto r = words(true); !r.isEmpty()) return r;
    m_new     = fresh(kind);
    m_drawing = true;
    m_act     = Drawing;
    const double k = m_new.size / std::max(1., m_styles.contains(m_tool) ? m_styles[m_tool]["size"].toDouble() : usual(m_tool)["size"].toDouble()); // of a large picture
    const auto done = [&](const QString& name) {
        m_hand << m_new;
        m_chosen  = {m_new.id};
        m_drawing = false;
        m_act     = Nothing;
        commit(name);
        emit styleChanged();
        return QStringLiteral("click");
    };
    switch (kind) {
        case Mark::Note:
            m_new.box = QRectF(p - QPointF(11, 11) * k, QSizeF(22, 22) * k);
            m_hand << m_new;
            m_chosen  = {m_new.id};
            m_drawing = false;
            m_act     = Nothing;
            startTyping(int(m_hand.size()) - 1, true);
            return "edit";
        case Mark::Step: {
            int n = 0;
            for (const auto& o : m_hand) if (o.kind == Mark::Step) n = std::max(n, o.corners);
            m_new.corners = n + 1;
            const double d = m_new.size * 1.9;
            m_new.box = QRectF(p - QPointF(d, d) / 2, QSizeF(d, d));
            return done("Number");
        }
        case Mark::Tick: {
            const auto   box = boxAround(quint64(leaf), p);
            const double d   = 13 * k;
            m_new.box = box ? *box : QRectF(p - QPointF(d, d) / 2, QSizeF(d, d));
            return done("Checkmark");
        }
        case Mark::Stamp: {
            for (const auto& t : Draw::stamps()) if (t.id == m_new.sign) { m_new.text = t.words; m_new.line = t.colour; }
            if (m_new.text.isEmpty()) m_new.text = m_new.sign.toUpper();
            m_new.box = QRectF(p, QSizeF(1, 1));
            m_new     = Draw::fitted(m_new);
            m_new.box.moveCenter(p);
            return done("Stamp");
        }
        case Mark::Sign: {
            if (m_signature.isEmpty()) {
                m_drawing = false;
                m_act     = Nothing;
                emit wanted("signature");
                return "click";
            }
            sign(leaf, m_signature, x, y);
            return "click";
        }
        case Mark::Pen:
        case Mark::Marker: m_new.points = {p}; break;
        case Mark::Line:
        case Mark::Arrow:
        case Mark::Length: m_new.points = {p, p}; break;
        case Mark::Angle: m_new.points = {p, p, p}; break;
        case Mark::Highlight:
        case Mark::Underline:
        case Mark::Strike: m_new.rects = {QRectF(p, QSizeF(0, 0))}; break;
        default: m_new.box = QRectF(p, QSizeF(0, 0)); break;
    }
    emit changed();
    return "draw";
}

void Bench::drag(double leaf, double x, double y, double unit, int holds, double) {
    if (m_act == Nothing || !m_folio)
        return;
    const QPointF p(x, y);
    m_unit = unit;
    if (length(p - m_from) > 3 * unit) m_went = true;
    const bool even = holds & Shift, middle = holds & Option, free = holds & Command;
    if (m_act == Wording) {
        const auto* l = m_folio->leaf(quint64(leaf));
        const auto  w = m_folio->words(quint64(leaf));
        if (!l || !w || w->empty()) return;
        const int at = w->at(l->shown().inverted().map(p));
        if (at < 0) return;
        const auto part = m_text.step >= 3 ? w->paragraph(at) : m_text.step == 2 ? w->word(at) : std::pair{at, at};
        const Spot a{m_text.from.leaf, m_text.first.first}, b{quint64(leaf), part.second};
        const bool back = m_folio->at(quint64(leaf)) < m_folio->at(a.leaf) || (quint64(leaf) == a.leaf && at < m_text.first.first);
        back ? setText({a.leaf, m_text.first.second}, {quint64(leaf), part.first}) : setText(a, b);
        return;
    }
    if (quint64(leaf) != m_leaf || !m_went)
        return;
    switch (m_act) {
        case Areaing: {
            const auto   s = m_folio->leaf(m_leaf)->size;
            QVariantList points;
            const auto   put = [&](const QPointF& q) { points << std::clamp(q.x() / s.width(), 0., 1.) << std::clamp(q.y() / s.height(), 0., 1.); };
            if (m_tool == "area-lasso") {
                if (length(p - m_new.points.last()) > 2 * unit) m_new.points << p;
                for (const auto& q : m_new.points) put(q);
            } else {
                QPointF d = p - m_from;
                if (even) { const double r = std::max(std::abs(d.x()), std::abs(d.y())); d = {d.x() < 0 ? -r : r, d.y() < 0 ? -r : r}; }
                put(middle ? m_from - d : m_from);
                put(m_from + d);
            }
            m_area = {{"leaf", leaf}, {"kind", m_tool.mid(5)}, {"points", points}};
            emit areaChanged();
            return;
        }
        case Banding:
            m_band = QRectF(m_from, p);
            m_chosen.clear();
            for (const auto& m : m_hand) if (m_band.normalized().intersects(m.bounds())) m_chosen << m.id;
            emit changed();
            return;
        case Moving: {
            QPointF by = p - m_from;
            if (even) std::abs(by.x()) > std::abs(by.y()) ? by.setY(0) : by.setX(0);
            QRectF all;
            for (const auto& m : m_before) if (m_chosen.contains(m.id)) all |= m.bounds();
            m_guides.clear();
            if (!free) by += snapped(all.translated(by), unit, !even || by.x() != 0, !even || by.y() != 0);
            for (const int i : picked()) m_hand[i] = m_before[i].moved(by);
            m_readout.clear();
            break;
        }
        case Pulling: {
            const int i = picked().value(0, -1);
            if (i < 0) return;
            QPointF to = p;
            m_guides.clear();
            const auto& was = m_before[i];
            if (!free && !even && was.turn == 0 && Mark::handleShape(was, m_handle) == "size") {
                const bool across = m_handle != 1 && m_handle != 5, down = m_handle != 3 && m_handle != 7;
                to += snapped(QRectF(p, QSizeF(0, 0)), unit, across, down);
            }
            auto m = was.pulled(m_handle, to, even, middle);
            if (m.kind == Mark::Text || (m.kind == Mark::Stamp && m_handle < 8)) m = Draw::fitted(m);
            told(m);
            m_hand[i] = m;
            m_readout = m_handle == 8 ? neat(m.turn > 180 ? m.turn - 360 : m.turn) + QStringLiteral("°") : m.kind == Mark::Loupe && m_handle == 9 ? neat(m.power) + QStringLiteral("×") : tellSize(m);
            break;
        }
        case Drawing: {
            QPointF to = p;
            m_guides.clear();
            if (m_new.kind == Mark::Pen || m_new.kind == Mark::Marker) {
                if (even) m_new.points = {m_from, std::abs(p.x() - m_from.x()) > std::abs(p.y() - m_from.y()) ? QPointF(p.x(), m_from.y()) : QPointF(m_from.x(), p.y())};
                else m_new.points << p;
            } else if (m_new.kind == Mark::Line || m_new.kind == Mark::Arrow || m_new.kind == Mark::Length) {
                m_new.points = {m_from, m_from};
                if (even) { const auto d = p - m_from; const double a = std::round(std::atan2(d.y(), d.x()) / (M_PI / 12)) * (M_PI / 12); to = m_from + QPointF(std::cos(a), std::sin(a)) * length(d); } // steps of 15 degrees
                m_new.points[1] = to;
                if (middle) m_new.points[0] = m_from * 2 - to;
                told(m_new);
                m_readout = tellSize(m_new);
            } else if (m_new.kind == Mark::Angle) {
                m_new.points = {to, m_from, to};
            } else if (Mark::onWords(m_new.kind)) {
                m_new.rects = {QRectF(m_from, p).normalized()};
            } else {
                if (!free && !even && m_new.kind != Mark::Text) to += snapped(QRectF(p, QSizeF(0, 0)), unit, true, true);
                QPointF d = to - m_from;
                if (even || m_new.kind == Mark::Loupe) { const double r = std::max(std::abs(d.x()), std::abs(d.y())); d = {d.x() < 0 ? -r : r, d.y() < 0 ? -r : r}; }
                m_new.box = (middle || m_new.kind == Mark::Loupe ? QRectF(m_from - d, m_from + d) : QRectF(m_from, m_from + d)).normalized();
                if (m_new.kind == Mark::Speech) m_new.tip = QPointF(-m_new.box.width() * 0.3, m_new.box.height() * 0.5 + std::max(14 * unit, m_new.box.height() * 0.35));
                m_readout = tellSize(m_new);
            }
            break;
        }
        default: break;
    }
    show();
    emit changed();
}

void Bench::release(double leaf, double x, double y, double unit, int holds) {
    if (!m_folio || m_act == Nothing)
        return;
    drag(leaf, x, y, unit, holds);
    const auto act = std::exchange(m_act, Nothing);
    m_guides.clear();
    m_readout.clear();
    if (act == Wording) {
        if (!m_tool.isEmpty() && hasText()) markText(m_tool);
        return emit changed();
    }
    if (act == Banding) {
        m_band = {};
        emit styleChanged();
        return emit changed();
    }
    if (act == Areaing) {
        if (!m_went) setArea({});
        return emit changed();
    }
    if (act == Moving || act == Pulling) {
        if (m_went) commit(act == Moving ? "Move" : m_handle == 8 && Mark::boxed(m_hand[picked().value(0)].kind) ? "Rotate" : "Change");
        else m_folio->endDraft();
        return emit changed();
    }
    // Drawing
    const auto stop = [&] { m_drawing = false; m_folio->endDraft(); emit changed(); };
    auto&      m    = m_new;
    if (m.kind == Mark::Pen || m.kind == Mark::Marker) {
        if (!m_went) m.points = {m_from, m_from + QPointF(0.01, 0)};  // a dot
        if (m_tool == "sketch" && m_went) {
            const auto s = Smooth::guess(m.points);
            if (s.kind == "line") {
                m.kind   = Mark::Line;
                m.points = {s.points.value(0), s.points.value(1)};
            } else if (s.kind == "rect" || s.kind == "oval") {
                m.kind = s.kind == "rect" ? Mark::Rect : Mark::Oval;
                m.box  = s.box;
                m.points.clear();
            } else if (s.kind == "polygon") {
                m.points = s.points;
                m.points << s.points.first();
            } else
                m.points = Smooth::calm(m.points, 1.2 * unit);
        } else
            m.points = Smooth::calm(m.points, 1.2 * unit);
    } else if (m.kind == Mark::Angle) {
        if (!m_went) return stop();
        m_act = Arming;                                        // now the other arm follows the pointer
        return emit changed();
    } else if (m.kind == Mark::Text) {
        if (!m_went) {
            // On a printed line the words stand on it, as they would when written with a pen.
            const auto   line = lineBelow(m_leaf, m_from);
            const double high = m.size * 1.25 + 2 * Draw::room(m);
            m.box = line ? QRectF(line->left(), line->top() - high + Draw::room(m) + m.size * 0.18, line->width(), high) : QRectF(m_from.x(), m_from.y() - high / 2, m.size * 1.2, high);
            m_typingNew = !line;
        }
        m.box.setHeight(std::max(m.box.height(), m.size * 1.25 + 2 * Draw::room(m)));
        const bool own = !m_went && m_typingNew;               // it grows with its words
        m_hand << m;
        m_chosen  = {m.id};
        m_drawing = false;
        startTyping(int(m_hand.size()) - 1, true);
        m_typingNew = true;
        if (own) m_hand.last().ends = -1;                      // a sign for type()
        return emit changed();
    } else if (!m_went || (Mark::boxed(m.kind) && (m.box.width() < 3 * unit || m.box.height() < 3 * unit))) {
        if (m.kind == Mark::Redact || Mark::onWords(m.kind) || m.kind == Mark::Length) return stop();
        // A click is enough: it gets a usual size.
        const double w = m.size * 7, h = m.kind == Mark::Speech || m.kind == Mark::Rect ? w * 0.6 : w;
        if (Mark::boxed(m.kind)) {
            m.box = QRectF(m_from - QPointF(w, h) / 2, QSizeF(w, h));
            m.tip = QPointF(-w * 0.3, h * 0.85);
        } else
            m.points = {m_from, m_from + QPointF(w, 0)};
    }
    const auto name = Mark::title(m.kind);
    m_hand << m;
    m_chosen  = {m.id};
    m_drawing = false;
    const bool types = m.kind == Mark::Speech;
    commit(name);
    if (m.kind == Mark::Pen || m.kind == Mark::Marker || Mark::onWords(m.kind)) m_chosen.clear(); // the next stroke follows at once
    emit changed();
    emit styleChanged();
    if (types) startTyping(int(m_hand.size()) - 1, false);
}

void Bench::follow(double leaf, double x, double y, double unit) {
    if (m_act != Arming || quint64(leaf) != m_leaf)
        return;
    m_unit = unit;
    m_new.points[2] = QPointF(x, y);
    told(m_new);
    m_readout = m_new.text;
    show();
    emit changed();
}
void Bench::cancel() {
    if (m_typing) return endTyping();
    if (m_act != Nothing) {
        m_act     = Nothing;
        m_drawing = false;
        m_guides.clear();
        m_readout.clear();
        m_band = {};
        begin(m_leaf);
        if (m_folio) m_folio->endDraft();
        return emit changed();
    }
    if (!m_area.isEmpty()) return setArea({});
    if (!m_chosen.isEmpty()) return letGo();
    if (hasText()) return noText();
    setTool({});
}
QString Bench::over(double leaf, double x, double y, double unit) {
    const auto* l = m_folio ? m_folio->leaf(quint64(leaf)) : nullptr;
    if (!l)
        return {};
    const QPointF p(x, y), q = l->shown().inverted().map(p);
    const auto    onWord = [&] { const auto w = m_folio->words(quint64(leaf)); return w && w->over(q); };
    if (m_tool == "text") return "text";
    if (m_tool == "highlight" || m_tool == "underline" || m_tool == "strike" || m_tool == "redact") return onWord() ? "text" : "cross";
    if (!m_tool.isEmpty()) return "cross";
    if (m_unit != unit) {                                      // the handles stand off by pixels
        m_unit = unit;
        emit changed();
    }
    if (quint64(leaf) == m_leaf)
        for (const auto& h : handles())
            if (const auto m = h.toMap(); length(QPointF(m["x"].toDouble(), m["y"].toDouble()) - p) < 9 * unit) return m["shape"].toString();
    for (const auto& m : l->marks)
        if ((l->shown().isIdentity() ? m : m.mapped(l->shown())).hit(p, 4 * unit, m_chosen.contains(m.id))) return Mark::onWords(m.kind) ? "point" : "move";
    return onWord() ? "text" : "";
}

// ---- what is chosen ------------------------------------------------------------------------------------------------------------------------------
void Bench::choose(double leaf, const QVariantList& marks) {
    if (m_typing) endTyping();
    begin(quint64(leaf));
    m_chosen.clear();
    for (const auto& v : marks) m_chosen << quint64(v.toDouble());
    emit changed();
    emit styleChanged();
}
void Bench::chooseAll(double leaf) {
    QVariantList all;
    if (const auto* l = m_folio ? m_folio->leaf(quint64(leaf)) : nullptr) for (const auto& m : l->marks) all << double(m.id);
    choose(leaf, all);
}
void Bench::letGo() {
    if (m_typing) endTyping();
    if (m_chosen.isEmpty()) return;
    m_chosen.clear();
    emit changed();
    emit styleChanged();
}
void Bench::remove() {
    if (m_chosen.isEmpty() || !m_folio) return;
    begin(m_leaf);
    const auto n = m_chosen.size();
    m_hand.removeIf([&](const Mark& m) { return m_chosen.contains(m.id); });
    m_chosen.clear();
    commit(n == 1 ? "Delete" : "Delete Annotations");
    emit styleChanged();
}
void Bench::duplicate() {
    if (m_chosen.isEmpty() || !m_folio) return;
    begin(m_leaf);
    QSet<quint64> now;
    QHash<quint64, quint64> groups;
    const double by = 12 * m_unit;
    for (const int i : picked()) {
        auto m = m_hand[i].moved({by, by});
        m.id   = m_folio->nextMark();
        if (m.group) { if (!groups.contains(m.group)) groups[m.group] = m.id; m.group = groups[m.group]; }
        now << m.id;
        m_hand << m;
    }
    m_chosen = now;
    commit("Duplicate");
}
void Bench::nudge(double dx, double dy) {
    if (m_chosen.isEmpty() || !m_folio) return;
    begin(m_leaf);
    for (const int i : picked()) if (!Mark::onWords(m_hand[i].kind)) m_hand[i] = m_hand[i].moved(QPointF(dx, dy) * m_unit);
    commit("Move", "nudge");
}
void Bench::order(const QString& where) {
    if (m_chosen.isEmpty() || !m_folio) return;
    begin(m_leaf);
    const auto mine = [&](const Mark& m) { return m_chosen.contains(m.id); };
    if (where == "front") std::stable_partition(m_hand.begin(), m_hand.end(), [&](const Mark& m) { return !mine(m); });
    else if (where == "back") std::stable_partition(m_hand.begin(), m_hand.end(), mine);
    else if (where == "up") { for (auto i = m_hand.size() - 2; i >= 0; --i) if (mine(m_hand[i]) && !mine(m_hand[i + 1])) m_hand.swapItemsAt(i, i + 1); }
    else for (qsizetype i = 1; i < m_hand.size(); ++i) if (mine(m_hand[i]) && !mine(m_hand[i - 1])) m_hand.swapItemsAt(i, i - 1);
    commit("Arrange");
}
void Bench::align(const QString& how) {
    if (m_chosen.isEmpty() || !m_folio) return;
    begin(m_leaf);
    auto   p = picked();
    QRectF all;
    for (const int i : p) all |= m_hand[i].bounds();
    if (p.size() == 1) all = QRectF(QPointF(), m_folio->leaf(m_leaf)->seen()); // one alone: on the page
    if (how == "across" || how == "down") {                    // the same gap between all of them
        const bool   x = how == "across";
        const auto   at = [&](int i) { const auto b = m_hand[i].bounds(); return x ? b.left() : b.top(); };
        const auto   wide = [&](int i) { const auto b = m_hand[i].bounds(); return x ? b.width() : b.height(); };
        std::sort(p.begin(), p.end(), [&](int a, int b) { return at(a) < at(b); });
        double sum = 0;
        for (const int i : p) sum += wide(i);
        const double gap = p.size() > 2 ? ((x ? all.width() : all.height()) - sum) / double(p.size() - 1) : 0;
        if (p.size() < 3) return;
        double now = x ? all.left() : all.top();
        for (const int i : p) { const double by = now - at(i), w = wide(i); m_hand[i] = m_hand[i].moved(x ? QPointF(by, 0) : QPointF(0, by)); now += w + gap; }
    } else
        for (const int i : p) {
            const auto b = m_hand[i].bounds();
            QPointF    by;
            if (how == "left") by.setX(all.left() - b.left());
            if (how == "middle") by.setX(all.center().x() - b.center().x());
            if (how == "right") by.setX(all.right() - b.right());
            if (how == "top") by.setY(all.top() - b.top());
            if (how == "centre") by.setY(all.center().y() - b.center().y());
            if (how == "bottom") by.setY(all.bottom() - b.bottom());
            m_hand[i] = m_hand[i].moved(by);
        }
    commit("Align");
}
void Bench::group(bool on) {
    if (m_chosen.isEmpty() || !m_folio) return;
    begin(m_leaf);
    const auto g = on ? m_folio->nextMark() : 0;
    for (const int i : picked()) m_hand[i].group = g;
    commit(on ? "Group" : "Ungroup");
}

void Bench::copy() {
    auto* data = new QMimeData;
    if (hasText()) data->setText(text());
    else if (!m_chosen.isEmpty()) {
        begin(m_leaf);
        QJsonArray  all;
        QStringList words;
        QRectF      box;
        QList<Mark> marks;
        for (const int i : picked()) {
            const auto& m = m_hand[i];
            auto        o = m.json();
            if (!m.image.isNull()) {
                QByteArray png;
                QBuffer    f(&png);
                f.open(QIODevice::WriteOnly);
                m.image.save(&f, "PNG");
                o["image"] = QString::fromLatin1(png.toBase64());
            }
            all << o;
            marks << m;
            box |= m.painted();
            if (!m.text.isEmpty()) words << m.text;
        }
        data->setData(OURS, QJsonDocument(all).toJson(QJsonDocument::Compact));
        if (!words.isEmpty()) data->setText(words.join('\n'));
        // Other apps get a picture of it.
        const double k = std::min(3., 3000 / std::max(1., std::max(box.width(), box.height())));
        QImage image((box.size() * k).toSize().expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        {
            QPainter p(&image);
            p.scale(k, k);
            p.translate(-box.topLeft());
            Draw::all(p, marks, {box, {}, k, true});
        }
        data->setImageData(image);
    } else {
        delete data;
        return;
    }
    QGuiApplication::clipboard()->setMimeData(data);
}
void Bench::cut() {
    if (m_chosen.isEmpty()) return;
    copy();
    remove();
}
bool Bench::mayPaste() const {
    const auto* d = QGuiApplication::clipboard()->mimeData();
    return d && (d->hasFormat(OURS) || d->hasImage() || d->hasText());
}
void Bench::paste(double leaf, double x, double y) {
    const auto* d = QGuiApplication::clipboard()->mimeData();
    if (!d || !m_folio || !m_folio->leaf(quint64(leaf)))
        return;
    if (d->hasFormat(OURS)) {
        begin(quint64(leaf));
        QList<Mark> all;
        QRectF      box;
        for (const auto& v : QJsonDocument::fromJson(d->data(OURS)).array()) {
            auto m = Mark::read(v.toObject());
            if (m.kind == Mark::KINDS) continue;
            m.image = QImage::fromData(QByteArray::fromBase64(v.toObject()["image"].toString().toLatin1()), "PNG");
            m.id    = m_folio->nextMark();
            box |= m.bounds();
            all << m;
        }
        if (all.isEmpty()) return;
        // Where it was, if that is on this page; if something lies there already, a little beside it.
        const QRectF page(QPointF(), m_folio->leaf(m_leaf)->seen());
        QPointF by = page.contains(box.center()) ? QPointF() : QPointF(x, y) - box.center();
        while (std::any_of(m_hand.begin(), m_hand.end(), [&](const Mark& o) { return length(o.bounds().center() - all[0].bounds().center() - by) < 2 * m_unit; })) by += QPointF(12, 12) * m_unit;
        m_chosen.clear();
        for (const auto& m : all) { m_hand << m.moved(by); m_chosen << m.id; }
        commit("Paste");
        return emit styleChanged();
    }
    if (d->hasImage()) return place(leaf, qvariant_cast<QImage>(d->imageData()), x, y);
    if (d->hasText() && !d->text().trimmed().isEmpty()) {
        begin(quint64(leaf));
        auto m = fresh(Mark::Text);
        m.text = d->text().left(20000).trimmed();
        const double most = m_folio->leaf(m_leaf)->seen().width() * 0.7;
        m.box = QRectF(x, y, std::min(most, Draw::wordSize(m, 0).width() + 2 * Draw::room(m)), 1);
        m     = Draw::fitted(m);
        m.box.moveCenter({x, y});
        m_hand << m;
        m_chosen = {m.id};
        commit("Paste");
        emit styleChanged();
    }
}
void Bench::place(double leaf, const QImage& given, double x, double y) {
    if (given.isNull() || !m_folio || !m_folio->leaf(quint64(leaf)))
        return;
    begin(quint64(leaf));
    auto m  = fresh(Mark::Picture);
    m.line  = Qt::black;
    m.image = given.convertToFormat(given.hasAlphaChannel() ? QImage::Format_ARGB32 : QImage::Format_RGB32);
    const auto page = m_folio->leaf(m_leaf)->seen();
    QSizeF     s    = m_folio->pictures() ? QSizeF(given.size()) : QSizeF(given.size()) * 72 / 144;
    if (s.width() > page.width() * 0.8 || s.height() > page.height() * 0.8) s.scale(page * 0.8, Qt::KeepAspectRatio);
    m.box = QRectF(QPointF(x - s.width() / 2, y - s.height() / 2), s);
    m_hand << m;
    m_chosen = {m.id};
    commit("Insert Image");
    emit styleChanged();
}
void Bench::put(double leaf, const QString& kind, const QRectF& box) {
    const auto k = Mark::kindOf(kind);
    if (k == Mark::KINDS || !m_folio || !m_folio->leaf(quint64(leaf)))
        return;
    begin(quint64(leaf));
    const auto was = std::exchange(m_tool, kind);
    auto       m   = fresh(k);
    m_tool = was;
    m.box  = box;
    if (k == Mark::Redact || drawnAsBox(k)) {
        m_hand << m;
        m_chosen = {m.id};
        commit(Mark::title(k));
    }
}
void Bench::sign(double leaf, const QVariantMap& s, double x, double y) {
    if (!m_folio || !m_folio->leaf(quint64(leaf)))
        return;
    begin(quint64(leaf));
    auto m   = fromSignature(s);
    m.id     = m_folio->nextMark();
    m.when   = QDateTime::currentDateTime();
    m.line   = (m_styles.contains("sign") ? m_styles["sign"] : usual("sign"))["line"].value<QColor>();
    m.sign   = s["id"].toString();
    const double wide = m_folio->leaf(m_leaf)->seen().width() * 0.24, ratio = shapeOf(s);
    // It stands on a line, if there is one where it was put.
    const auto line = lineBelow(m_leaf, {x, y});
    m.box = QRectF(x - wide / 2, y - wide / ratio / 2, wide, wide / ratio);
    if (line) m.box.moveBottom(line->top() + m.box.height() * 0.12);
    m_hand << m;
    m_chosen  = {m.id};
    m_drawing = false;
    m_act     = Nothing;
    commit("Signature");
    setTool({});
    m_chosen = {m.id};
    emit changed();
    emit styleChanged();
}

// ---- typing ------------------------------------------------------------------------------------------------------------------------------------------
void Bench::startTyping(int i, bool isNew) {
    m_typing    = m_hand[i].id;
    m_typingNew = isNew;
    m_typed     = m_hand[i].text;
    m_chosen    = {m_typing};
    show();
    emit changed();
    emit styleChanged();
    emit editingChanged();
}
void Bench::edit() {
    const auto p = picked();
    if (p.size() == 1 && Mark::wordy(m_hand[p[0]].kind)) startTyping(p[0], false);
}
QVariantMap Bench::editing() const {
    if (!m_typing)
        return {};
    for (const auto& m : m_hand)
        if (m.id == m_typing) {
            const double g = Draw::room(m);
            auto         e = rect(m.kind == Mark::Note ? m.box : m.box.adjusted(g, g, -g, -g));
            if (m.kind == Mark::Speech) { auto t = m; t.text = m_typed; const auto s = Draw::wordSize(t, m.box.width() - 2 * g); e["y"] = std::max(m.box.top() + g, m.box.center().y() - s.height() / 2); }
            e["leaf"]   = double(m_leaf);
            e["id"]     = double(m.id);
            e["kind"]   = Mark::name(m.kind);
            e["text"]   = m_typed;
            e["turn"]   = m.turn;
            e["size"]   = m.size;
            e["font"]   = m.font;
            e["bold"]   = m.bold;
            e["italic"] = m.italic;
            e["align"]  = m.align;
            e["opacity"] = m.opacity;
            e["grows"]  = m.ends == -1;
            e["colour"] = m.kind == Mark::Speech ? (m.fill.alpha() > 60 && m.fill.lightnessF() < 0.45 ? QColor(Qt::white) : QColor("#1d1d1f")) : m.line;
            return e;
        }
    return {};
}
void Bench::type(const QString& text) {
    for (auto& m : m_hand)
        if (m.id == m_typing) {
            m_typed = text;
            if (m.kind == Mark::Text) {
                auto t = m;
                t.text = text;
                if (m.ends == -1) {                            // as wide as its words, up to the edge of the page
                    const double g = 2 * Draw::room(m), most = m_folio->leaf(m_leaf)->seen().width() - m.box.left();
                    t.box.setWidth(std::clamp(Draw::wordSize(t, 0).width() + g, m.size * 1.2, std::max(m.size * 4, most)));
                }
                t       = Draw::fitted(t);
                m.box   = t.box;
            }
            show();
            emit changed();
            emit editingChanged();
        }
}
void Bench::endTyping(bool keep) {
    if (!m_typing)
        return;
    const auto id = std::exchange(m_typing, 0);
    const auto i  = std::find_if(m_hand.begin(), m_hand.end(), [&](const Mark& m) { return m.id == id; });
    if (i != m_hand.end()) {
        const auto was = i->text;
        const auto kind = i->kind;
        if (keep) i->text = m_typed;
        if (i->ends == -1) i->ends = 1;
        if ((kind == Mark::Text && i->text.trimmed().isEmpty()) || (!keep && m_typingNew)) {
            m_hand.erase(i);
            m_chosen.clear();
            m_typingNew ? m_folio->endDraft() : commit("Delete");
            begin(m_leaf);
        } else if (m_typingNew || i->text != was)
            commit(m_typingNew ? Mark::title(kind) : "Typing");
        else
            m_folio->endDraft();
    }
    m_typingNew = false;
    emit editingChanged();
    emit changed();
}

// ---- words of the page -------------------------------------------------------------------------------------------------------------------------------
void Bench::setText(Spot from, Spot to) {
    m_text.from = from;
    m_text.to   = to;
    emit textChanged();
}
void Bench::noText() {
    if (!m_text.from.leaf) return;
    setText({}, {});
}
std::pair<Bench::Spot, Bench::Spot> Bench::inOrder() const {
    auto a = m_text.from, b = m_text.to;
    const int i = m_folio->at(a.leaf), k = m_folio->at(b.leaf);
    if (i > k || (i == k && a.at > b.at)) std::swap(a, b);
    return {a, b};
}
QVariantList Bench::textMarks(double leaf) const {
    QVariantList all;
    if (!hasText() || !m_folio)
        return all;
    const auto [a, b] = inOrder();
    const int  i = m_folio->at(quint64(leaf)), from = m_folio->at(a.leaf), to = m_folio->at(b.leaf);
    if (i < from || i > to || from < 0)
        return all;
    const auto w = m_folio->words(quint64(leaf));
    if (!w)
        return all;
    const auto s = m_folio->leaf(quint64(leaf))->shown();
    for (const auto& r : w->marks(i == from ? a.at : 0, i == to ? b.at : w->size())) all << rect(s.mapRect(r));
    return all;
}
QString Bench::text() const {
    if (!hasText() || !m_folio)
        return {};
    const auto  [a, b] = inOrder();
    const int   from = m_folio->at(a.leaf), to = m_folio->at(b.leaf);
    QStringList all;
    for (int i = from; i >= 0 && i <= to; ++i) {
        const auto id = quint64(m_folio->leafAt(i));
        if (const auto w = m_folio->words(id)) all << w->between(i == from ? a.at : 0, i == to ? b.at : w->size());
    }
    return all.join('\n');
}
void Bench::allText() {
    if (!m_folio || !m_folio->count())
        return;
    letGo();
    const auto last = quint64(m_folio->leafAt(m_folio->pictures() ? m_folio->current() : m_folio->count() - 1)), first = quint64(m_folio->pictures() ? m_folio->currentLeaf() : m_folio->leafAt(0));
    const auto w    = m_folio->words(last);
    setText({first, 0}, {last, w ? w->size() : 0});
}
void Bench::markText(const QString& kind) {
    const auto k = Mark::kindOf(kind);
    if (!hasText() || !m_folio || !(Mark::onWords(k) || k == Mark::Redact))
        return;
    const auto [a, b] = inOrder();
    const int from = m_folio->at(a.leaf), to = m_folio->at(b.leaf);
    const auto was = std::exchange(m_tool, kind);
    QHash<int, QList<Mark>> all;
    for (int i = from; i >= 0 && i <= to; ++i) {
        const auto id = quint64(m_folio->leafAt(i));
        const auto w  = m_folio->words(id);
        if (!w) continue;
        const auto rects = w->marks(i == from ? a.at : 0, i == to ? b.at : w->size()); // in the space of the marks already
        if (rects.isEmpty()) continue;
        if (k == Mark::Redact)
            for (const auto& r : rects) { auto m = fresh(k); m.box = r.adjusted(-1, -0.5, 1, 0.5); all[i] << m; }
        else {
            auto m  = fresh(k);
            m.rects = rects;
            all[i] << m;
        }
    }
    m_tool = was;
    if (!all.isEmpty())
        m_folio->change(Mark::title(k), [&](State& s) { for (auto it = all.begin(); it != all.end(); ++it) { s.leaves[it.key()].marks += it.value(); s.leaves[it.key()].rev = Folio::fresh(); } });
    noText();
}

// ---- parts of a picture ----------------------------------------------------------------------------------------------------------------------------------
void Bench::setArea(const QVariantMap& a) {
    if (m_area == a) return;
    m_area = a;
    emit areaChanged();
}

// ---- measuring -------------------------------------------------------------------------------------------------------------------------------------------
void Bench::calibrate(double real, const QString& unit) {
    const auto p = picked();
    if (p.size() != 1 || m_hand[p[0]].kind != Mark::Length || !(real > 0) || unit.isEmpty())
        return;
    const double is = length(m_hand[p[0]].points[1] - m_hand[p[0]].points[0]);
    if (is <= 0) return;
    m_per         = real / is;
    m_measureUnit = unit;
    for (auto& m : m_hand) told(m);
    commit("Set Scale");
    emit measureChanged();
}
void Bench::uncalibrate() {
    m_per = 0;
    begin(m_leaf ? m_leaf : quint64(m_folio->currentLeaf()));
    for (auto& m : m_hand) told(m);
    commit("Set Scale");
    emit measureChanged();
}

// What is printed around a place: found by looking for dark pixels, two to a point.
std::optional<QRectF> Bench::boxAround(quint64 leaf, const QPointF& p) const {
    const auto* l = m_folio->leaf(leaf);
    if (!l) return {};
    const double k = l->picture() ? 1 : 2, reach = l->picture() ? 60 : 26;
    Press::Order o;
    o.leaf  = *l;
    o.marks = false;
    o.scale = k;
    o.area  = QRectF(p - QPointF(reach, reach), QSizeF(2 * reach, 2 * reach)) & QRectF(QPointF(), l->seen());
    QImage i;
    try { i = Press::the().sheet(o).convertToFormat(QImage::Format_Grayscale8); } catch (const Trouble&) { return {}; }
    if (i.isNull()) return {};
    const QPoint c = ((p - o.area.topLeft()) * k).toPoint();
    if (!i.rect().contains(c)) return {};
    const int  paper = i.constScanLine(c.y())[c.x()];
    const auto dark  = [&](int x, int y) { return i.rect().contains(x, y) && i.constScanLine(y)[x] < paper - 50; };
    const auto wall  = [&](int dx, int dy) {                   // a line across the way, not only a letter
        for (int d = 2; d < reach * k; ++d) {
            const int x = c.x() + dx * d, y = c.y() + dy * d;
            if (!i.rect().contains(x, y)) return -1;
            if (dark(x, y)) {
                int n = 0;
                for (int s = -4; s <= 4; ++s) n += dark(x + (dy ? s : 0), y + (dx ? s : 0)) || dark(x + (dy ? s : dx), y + (dx ? s : dy));
                return n >= 7 ? d : -1;
            }
        }
        return -1;
    };
    const int left = wall(-1, 0), right = wall(1, 0), up = wall(0, -1), down = wall(0, 1);
    if (left < 0 || right < 0 || up < 0 || down < 0) return {};
    const QRectF box(p - QPointF(left, up) / k, p + QPointF(right, down) / k);
    if (std::max(box.width(), box.height()) > 2.2 * std::min(box.width(), box.height())) return {}; // a line to write on, not a box to tick
    const double side = std::min(box.width(), box.height()) * 0.86;
    return QRectF(box.center() - QPointF(side, side) / 2, QSizeF(side, side));
}
std::optional<QRectF> Bench::lineBelow(quint64 leaf, const QPointF& p) const {
    const auto* l = m_folio->leaf(leaf);
    if (!l || l->picture()) return {};
    const double k = 2;
    Press::Order o;
    o.leaf  = *l;
    o.marks = false;
    o.scale = k;
    o.area  = QRectF(p.x() - 300, p.y() - 4, 600, 30) & QRectF(QPointF(), l->seen());
    QImage i;
    try { i = Press::the().sheet(o).convertToFormat(QImage::Format_Grayscale8); } catch (const Trouble&) { return {}; }
    if (i.isNull()) return {};
    const int cx = int((p.x() - o.area.left()) * k);
    for (int y = 0; y < i.height(); ++y) {
        const auto* row = i.constScanLine(y);
        if (cx < 0 || cx >= i.width() || row[cx] > 170) continue;
        int a = cx, b = cx;
        while (a > 0 && row[a - 1] <= 190) --a;
        while (b < i.width() - 1 && row[b + 1] <= 190) ++b;
        if (b - a < 40 * k) return {};                         // a letter is in the way
        const double left = std::max(o.area.left() + a / k, p.x() - 40 > o.area.left() + a / k ? p.x() - 2 : o.area.left() + a / k);
        return QRectF(left, o.area.top() + y / k, o.area.left() + b / k - left, 1);
    }
    return {};
}
