#include "Binder.hpp"
#include "Draw.hpp"

#include <QBuffer>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimeZone>
#include <algorithm>
#include <cmath>
#include <map>
#include <qpdf/Buffer.hh>
#include <qpdf/Pl_Flate.hh>
#include <qpdf/QPDF.hh>
#include <qpdf/QPDFAcroFormDocumentHelper.hh>
#include <qpdf/QPDFLogger.hh>
#include <qpdf/QPDFNameTreeObjectHelper.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFWriter.hh>

namespace {
    using Obj = QPDFObjectHandle;
    using namespace Binder;

    struct Enough {};                                          // stopped by the user
    std::string num(double v) { auto s = QByteArray::number(v, 'f', 4); while (s.contains('.') && (s.endsWith('0') || s.endsWith('.'))) { const bool dot = s.endsWith('.'); s.chop(1); if (dot) break; } return s == "-0" ? "0" : s.toStdString(); }
    Obj         real(double v) { return Obj::newReal(num(v)); }
    Obj         text(const QString& s) { return Obj::newUnicodeString(s.toStdString()); }
    QString     said(Obj o) { return o.isString() ? QString::fromStdString(o.getUTF8Value()) : QString(); }
    double      value(Obj o, double usual = 0) { return o.isNumber() ? o.getNumericValue() : usual; }
    std::string bytes(const QByteArray& b) { return b.toStdString(); }

    std::unique_ptr<QPDF> load(const QByteArray& b, const QByteArray& password) {
        auto q = std::make_unique<QPDF>();
        static const auto silent = [] { auto l = QPDFLogger::create(); l->setInfo(l->discard()); l->setWarn(l->discard()); l->setError(l->discard()); return l; }();
        q->setLogger(silent);
        q->setSuppressWarnings(true);
        q->setMaxWarnings(0);
        q->processMemoryFile("document", b.constData(), size_t(b.size()), password.isEmpty() ? nullptr : password.constData());
        return q;
    }

    // Where a point of the page as it is seen lies in the page's own space, which goes up and may be turned.
    struct Frame {
        int    turn = 0;
        double x0 = 0, y0 = 0, x1 = 595, y1 = 842;
        double high() const { return turn % 2 ? x1 - x0 : y1 - y0; }
        double wide() const { return turn % 2 ? y1 - y0 : x1 - x0; }
        QPointF user(const QPointF& p) const {
            switch (turn) {
                case 1: return {x0 + p.y(), y0 + p.x()};
                case 2: return {x1 - p.x(), y0 + p.y()};
                case 3: return {x1 - p.y(), y1 - p.x()};
                default: return {x0 + p.x(), y1 - p.y()};
            }
        }
        QPointF seen(const QPointF& u) const {
            switch (turn) {
                case 1: return {u.y() - y0, u.x() - x0};
                case 2: return {x1 - u.x(), u.y() - y0};
                case 3: return {y1 - u.y(), x1 - u.x()};
                default: return {u.x() - x0, y1 - u.y()};
            }
        }
        QRectF user(const QRectF& r) const { return QRectF(user(r.topLeft()), user(r.bottomRight())).normalized(); }
        QRectF seen(const QRectF& r) const { return QRectF(seen(r.topLeft()), seen(r.bottomRight())).normalized(); }
        std::string turned() const { static const char* const m[] = {"1 0 0 1", "0 1 -1 0", "-1 0 0 -1", "0 -1 1 0"}; return m[turn]; }
        // From the seen page with y upwards from its lower left corner
        std::string up() const {
            const double ex[] = {x0, x1, x1, x0}, ey[] = {y0, y0, y1, y1};
            return turned() + ' ' + num(ex[turn]) + ' ' + num(ey[turn]);
        }
    };
    QRectF rect(Obj a) {
        if (!a.isArray() || a.getArrayNItems() < 4)
            return {};
        return QRectF(QPointF(value(a.getArrayItem(0)), value(a.getArrayItem(1))), QPointF(value(a.getArrayItem(2)), value(a.getArrayItem(3)))).normalized();
    }
    Obj rect(const QRectF& r) { return Obj::newArray({real(r.left()), real(r.top()), real(r.right()), real(r.bottom())}); }
    Frame frameOf(QPDFPageObjectHelper page) {
        Frame      f;
        const auto turn = page.getAttribute("/Rotate", false);
        f.turn          = turn.isNumber() ? (int(std::lround(turn.getNumericValue() / 90)) % 4 + 4) % 4 : 0;
        const auto media = rect(page.getMediaBox());
        auto       crop  = rect(page.getCropBox());
        if (!media.isEmpty())
            crop = crop.isEmpty() ? media : crop & media;
        if (!crop.isEmpty()) {
            f.x0 = crop.left();
            f.y0 = crop.top();
            f.x1 = crop.right();
            f.y1 = crop.bottom();
        }
        return f;
    }
    // From the space of a sheet to how it is seen once it is cropped and turned
    QTransform after(const Sheet& s) {
        const QRectF c = s.crop.isEmpty() ? QRectF(QPointF(), s.size) : s.crop;
        const auto   t = QTransform::fromTranslate(-c.x(), -c.y());
        switch (((s.turn % 4) + 4) % 4) {
            case 1: return t * QTransform(0, 1, -1, 0, c.height(), 0);
            case 2: return t * QTransform(-1, 0, 0, -1, c.width(), c.height());
            case 3: return t * QTransform(0, -1, 1, 0, 0, c.width());
            default: return t;
        }
    }

    QString date(const QDateTime& t) { return (t.isValid() ? t : QDateTime::currentDateTime()).toUTC().toString("'D:'yyyyMMddHHmmss'Z'"); }
    QDateTime date(const QString& s) {
        const auto d = s.startsWith("D:") ? s.mid(2) : s;
        auto       t = QDateTime::fromString(d.left(14), "yyyyMMddHHmmss");
        if (!t.isValid())
            t = QDateTime(QDate::fromString(d.left(8), "yyyyMMdd"), QTime(0, 0));
        t.setTimeZone(QTimeZone::utc());
        if (d.size() >= 17 && (d[14] == '+' || d[14] == '-'))
            t = t.addSecs((d[14] == '+' ? -1 : 1) * (d.mid(15, 2).toInt() * 3600 + d.mid(18, 2).toInt() * 60));
        return t.toLocalTime();
    }
    QColor colour(Obj a) {
        if (!a.isArray())
            return {};
        const auto c = [&](int i) { return float(std::clamp(value(a.getArrayItem(i)), 0., 1.)); };
        switch (a.getArrayNItems()) {
            case 1: return QColor::fromRgbF(c(0), c(0), c(0));
            case 3: return QColor::fromRgbF(c(0), c(1), c(2));
            case 4: return QColor::fromCmykF(c(0), c(1), c(2), c(3)).toRgb();
            default: return {};
        }
    }
    Obj colour(const QColor& c) { return Obj::newArray({real(c.redF()), real(c.greenF()), real(c.blueF())}); }

    // ---- reading notes ------------------------------------------------------------------------------------------------------------
    std::optional<Mark> understood(Obj a, const std::string& kind, const Frame& f, const Note& n) {
        Mark m;
        m.text    = n.text;
        m.author  = n.author;
        m.when    = n.when;
        m.opacity = std::clamp(value(a.getKey("/CA"), 1), 0.05, 1.);
        const auto style = a.getKey("/BS");
        m.width   = style.isDictionary() ? value(style.getKey("/W"), 1) : a.getKey("/Border").isArray() && a.getKey("/Border").getArrayNItems() > 2 ? value(a.getKey("/Border").getArrayItem(2), 1) : 1;
        if (style.isDictionary() && style.getKey("/S").isName() && style.getKey("/S").getName() == "/D")
            m.dash = 1;
        if (n.colour.isValid())
            m.line = n.colour;
        const auto points = [&](Obj list) {
            QPolygonF p;
            for (int i = 0; list.isArray() && i + 1 < list.getArrayNItems() && i < 40000; i += 2)
                p << f.seen(QPointF(value(list.getArrayItem(i)), value(list.getArrayItem(i + 1))));
            return p;
        };
        if (kind == "/Highlight" || kind == "/Underline" || kind == "/StrikeOut" || kind == "/Squiggly") {
            m.kind = kind == "/Highlight" ? Mark::Highlight : kind == "/StrikeOut" ? Mark::Strike : Mark::Underline;
            const auto q = points(a.getKey("/QuadPoints"));
            for (qsizetype i = 0; i + 3 < q.size(); i += 4)
                m.rects << QPolygonF(q.mid(i, 4)).boundingRect();
            if (m.rects.isEmpty())
                m.rects << n.box;
            return m;
        }
        if (kind == "/Text") {
            m.kind = Mark::Note;
            m.box  = n.box;
            if (!n.colour.isValid()) m.line = QColor("#ffd60a");
            return m;
        }
        if (kind == "/Ink") {
            const auto list = a.getKey("/InkList");
            if (!list.isArray() || list.getArrayNItems() != 1)
                return {};
            m.kind   = Mark::Pen;
            m.points = points(list.getArrayItem(0));
            return m.points.size() > 1 ? std::optional(m) : std::nullopt;
        }
        if (kind == "/Line") {
            m.points = points(a.getKey("/L"));
            if (m.points.size() != 2)
                return {};
            const auto ends  = a.getKey("/LE");
            const auto arrow = [&](int i) { return ends.isArray() && ends.getArrayNItems() > i && ends.getArrayItem(i).isName() && ends.getArrayItem(i).getName() != "/None"; };
            m.kind = arrow(0) || arrow(1) ? Mark::Arrow : Mark::Line;
            m.ends = arrow(0) && arrow(1) ? 2 : arrow(0) ? 3 : 1;
            return m;
        }
        if (kind == "/Square" || kind == "/Circle") {
            m.kind = kind == "/Square" ? Mark::Rect : Mark::Oval;
            m.box  = n.box.adjusted(m.width / 2, m.width / 2, -m.width / 2, -m.width / 2);
            if (const auto fill = colour(a.getKey("/IC")); fill.isValid())
                m.fill = fill;
            return m;
        }
        if (kind == "/FreeText") {                             // "/Helv 12 Tf 0 0 1 rg": size and colour
            m.kind = Mark::Text;
            m.box  = n.box;
            m.line = Qt::black;
            const auto da = said(a.getKey("/DA")).simplified().split(' ');
            for (qsizetype i = 1; i < da.size(); ++i) {
                if (da[i] == "Tf" && da[i - 1].toDouble() > 1) m.size = da[i - 1].toDouble();
                if (da[i] == "rg" && i >= 3) m.line = QColor::fromRgbF(std::clamp(da[i - 3].toFloat(), 0.f, 1.f), std::clamp(da[i - 2].toFloat(), 0.f, 1.f), std::clamp(da[i - 1].toFloat(), 0.f, 1.f));
                if (da[i] == "g") { const float v = std::clamp(da[i - 1].toFloat(), 0.f, 1.f); m.line = QColor::fromRgbF(v, v, v); }
            }
            const auto q = a.getKey("/Q");
            m.align      = q.isInteger() ? std::clamp(q.getIntValueAsInt(), 0, 2) : 0;
            m.font       = "Inter";
            return m;
        }
        return {};
    }

    std::optional<Mark> ours(Obj a, const QRectF& at, const QString& contents) {
        const auto o = a.getKey("/PrismMark");
        if (!o.isString())
            return {};
        const auto json = QJsonDocument::fromJson(QByteArray::fromStdString(o.getUTF8Value())).object();
        auto       m    = Mark::read(json);
        if (m.kind == Mark::KINDS)
            return {};
        // Another program moved it, or wrote something else into it: then ours is not true any more.
        const auto   r = json["rect"].toArray();
        const QRectF was(r.at(0).toDouble(), r.at(1).toDouble(), r.at(2).toDouble(), r.at(3).toDouble());
        if (r.size() != 4 || std::abs(was.left() - at.left()) + std::abs(was.top() - at.top()) + std::abs(was.width() - at.width()) + std::abs(was.height() - at.height()) > 1)
            return {};
        if (Mark::wordy(m.kind) && contents != m.text)
            return {};
        if (auto s = a.getKey("/PrismImage"); s.isStream()) {
            const auto b = s.getStreamData(qpdf_dl_generalized);
            m.image      = QImage::fromData(reinterpret_cast<const uchar*>(b->getBuffer()), int(b->getSize()), "PNG");
        }
        if ((m.kind == Mark::Picture && m.image.isNull()) || (m.kind == Mark::Sign && m.image.isNull() && m.points.isEmpty()))
            return {};
        return m;
    }

    // ---- writing ---------------------------------------------------------------------------------------------------------------
    struct Alive { QByteArray bytes; std::unique_ptr<QPDF> pdf; }; // what is taken from a file is read from it only when all is written
    std::vector<Obj> formsOf(QPDF& to, const Plate::Set& set, std::vector<Alive>& alive) {
        std::vector<Obj> all;
        if (set.pdf.isEmpty())
            return all;
        alive.push_back({set.pdf, nullptr});
        alive.back().pdf = load(alive.back().bytes, {});
        for (auto& p : QPDFPageDocumentHelper(*alive.back().pdf).getAllPages())
            all.push_back(to.copyForeignObject(p.getFormXObjectForPage()));
        return all;
    }
    Obj shining(QPDF& to, Obj form) {                          // the same, multiplied with what is below
        auto s = to.newStream("/M gs /F Do\n");
        auto d = s.getDict();
        d.replaceKey("/Type", Obj::newName("/XObject"));
        d.replaceKey("/Subtype", Obj::newName("/Form"));
        d.replaceKey("/BBox", form.getDict().getKey("/BBox"));
        auto res = Obj::parse("<< /ExtGState << /M << /Type /ExtGState /BM /Multiply >> >> /XObject << >> >>");
        res.getKey("/XObject").replaceKey("/F", form);
        d.replaceKey("/Resources", res);
        return s;
    }

    Obj annotation(QPDF& to, const Mark& m, Obj form, const Plate::Cell& cell, const Frame& f, const QTransform& later) {
        if (cell.multiply)
            form = shining(to, form);
        form.getDict().replaceKey("/Matrix", Obj::parse("[" + f.turned() + " 0 0]"));
        const auto r = f.user(cell.area);
        auto       a = Obj::newDictionary();
        const auto name = [&](const char* k, const std::string& v) { a.replaceKey(k, Obj::newName(v)); };
        const auto list = [&](const QPolygonF& points) { auto all = Obj::newArray(); for (const auto& p : points) { const auto u = f.user(p); all.appendItem(real(u.x())); all.appendItem(real(u.y())); } return all; };
        name("/Type", "/Annot");
        a.replaceKey("/Rect", rect(r));
        a.replaceKey("/F", Obj::newInteger(4));                // it is printed too
        a.replaceKey("/M", Obj::newString(date(m.when).toStdString()));
        a.replaceKey("/C", colour(m.line));
        a.replaceKey("/CA", real(m.opacity));
        a.replaceKey("/NM", text("prism-" + QString::number(m.id) + '-' + QString::number(m.when.toMSecsSinceEpoch(), 36)));
        if (!m.author.isEmpty())
            a.replaceKey("/T", text(m.author));
        auto style = Obj::newDictionary();
        style.replaceKey("/W", real(m.width));
        if (m.dash) {
            style.replaceKey("/S", Obj::newName("/D"));
            style.replaceKey("/D", Obj::newArray({real(m.width * 3), real(m.width * 2.4)}));
        }
        std::string kind = "/Stamp";
        switch (m.kind) {
            case Mark::Highlight:
            case Mark::Underline:
            case Mark::Strike: {
                kind = m.kind == Mark::Highlight ? "/Highlight" : m.kind == Mark::Underline ? "/Underline" : "/StrikeOut";
                QPolygonF q;
                for (const auto& b : m.rects) q << b.topLeft() << b.topRight() << b.bottomLeft() << b.bottomRight();
                a.replaceKey("/QuadPoints", list(q));
                break;
            }
            case Mark::Pen:
            case Mark::Marker: {
                kind = "/Ink";
                a.replaceKey("/InkList", Obj::newArray({list(m.points)}));
                a.replaceKey("/BS", style);
                break;
            }
            case Mark::Line:
            case Mark::Arrow:
                kind = "/Line";
                a.replaceKey("/L", list(m.points.first(2)));
                a.replaceKey("/BS", style);
                if (m.kind == Mark::Arrow)
                    a.replaceKey("/LE", Obj::newArray({Obj::newName(m.ends >= 2 ? "/ClosedArrow" : "/None"), Obj::newName(m.ends <= 2 ? "/ClosedArrow" : "/None")}));
                break;
            case Mark::Rect:
            case Mark::Oval:
            case Mark::Polygon:
            case Mark::Star:
                if (m.turn == 0 && m.kind <= Mark::Oval)
                    kind = m.kind == Mark::Rect ? "/Square" : "/Circle";
                else {
                    kind = "/Polygon";
                    a.replaceKey("/Vertices", list(Draw::outline(m).toFillPolygon()));
                }
                a.replaceKey("/BS", style);
                if (m.fill.alpha() > 0)
                    a.replaceKey("/IC", colour(m.fill));
                break;
            case Mark::Text:
                kind = "/FreeText";
                a.replaceKey("/DA", Obj::newString("/Helv " + num(m.size) + " Tf " + num(m.line.redF()) + ' ' + num(m.line.greenF()) + ' ' + num(m.line.blueF()) + " rg"));
                a.replaceKey("/Q", Obj::newInteger(m.align));
                break;
            case Mark::Note:
                kind = "/Text";
                name("/Name", "/Comment");
                break;
            default: name("/Name", "/Prism" + QString(Mark::title(m.kind)).remove(' ').toStdString()); break;
        }
        name("/Subtype", kind);
        if (!m.text.isEmpty())
            a.replaceKey("/Contents", text(m.text));
        auto look = Obj::newDictionary();
        look.replaceKey("/N", form);
        a.replaceKey("/AP", look);
        // And all of it, so that Prism can go on where it left off.
        auto json   = m.mapped(later).json();
        json["rect"] = QJsonArray{r.left(), r.top(), r.width(), r.height()};
        a.replaceKey("/PrismMark", text(QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact))));
        if (!m.image.isNull()) {
            QByteArray png;
            QBuffer    b(&png);
            b.open(QIODevice::WriteOnly);
            m.image.save(&b, "PNG");
            a.replaceKey("/PrismImage", to.newStream(bytes(png)));
        }
        return to.makeIndirectObject(a);
    }

    std::string raw(const QImage& i, bool alpha, bool grey) {
        std::string s;
        s.reserve(size_t(i.width()) * size_t(i.height()) * (alpha || grey ? 1 : 3));
        for (int y = 0; y < i.height(); ++y) {
            const auto* p = reinterpret_cast<const QRgb*>(i.constScanLine(y));
            for (int x = 0; x < i.width(); ++x)
                if (alpha) s += char(qAlpha(p[x]));
                else if (grey) s += char(qGreen(p[x]));
                else { s += char(qRed(p[x])); s += char(qGreen(p[x])); s += char(qBlue(p[x])); }
        }
        return s;
    }
    Obj pictureOf(QPDF& to, const QImage& given, const QByteArray& jpeg) {
        const auto make = [&](const QSize& size, const char* space, Obj stream) {
            auto d = stream.getDict();
            d.replaceKey("/Type", Obj::newName("/XObject"));
            d.replaceKey("/Subtype", Obj::newName("/Image"));
            d.replaceKey("/Width", Obj::newInteger(size.width()));
            d.replaceKey("/Height", Obj::newInteger(size.height()));
            d.replaceKey("/ColorSpace", Obj::newName(space));
            d.replaceKey("/BitsPerComponent", Obj::newInteger(8));
            d.replaceKey("/Interpolate", Obj::newBool(true));
            return stream;
        };
        const auto coded = [&](const std::string& data) { auto s = to.newStream(); s.replaceStreamData(data, Obj::newName("/DCTDecode"), Obj::newNull()); return s; };
        if (!jpeg.isEmpty())
            return make(given.size(), "/DeviceRGB", coded(bytes(jpeg)));
        const auto i = given.convertToFormat(given.hasAlphaChannel() ? QImage::Format_ARGB32 : QImage::Format_RGB32);
        bool clear = false, grey = true;
        QSet<QRgb> colours;
        for (int y = 0; y < i.height(); ++y)
            for (const auto *p = reinterpret_cast<const QRgb*>(i.constScanLine(y)), *end = p + i.width(); p < end; ++p) {
                clear |= qAlpha(*p) != 255;
                grey &= qRed(*p) == qGreen(*p) && qGreen(*p) == qBlue(*p);
                if (colours.size() < 300) colours.insert(*p);
            }
        // A drawing or a screenshot stays exact, a photograph becomes a JPEG: a tenth of the size.
        if (!clear && colours.size() >= 300) {
            QByteArray b;
            QBuffer    f(&b);
            f.open(QIODevice::WriteOnly);
            i.save(&f, "JPEG", 90);
            return make(i.size(), "/DeviceRGB", coded(bytes(b)));
        }
        auto s = make(i.size(), grey ? "/DeviceGray" : "/DeviceRGB", to.newStream(raw(i, false, grey)));
        if (clear)
            s.getDict().replaceKey("/SMask", make(i.size(), "/DeviceGray", to.newStream(raw(i, true, false))));
        return s;
    }

    Obj resources(QPDFPageObjectHelper page) {                 // the page's own: others may share the old ones
        auto r = page.getAttribute("/Resources", true);
        if (!r.isDictionary())
            r = Obj::newDictionary();
        page.getObjectHandle().replaceKey("/Resources", r);
        return r;
    }
    void give(Obj res, const std::string& kind, const std::string& name, Obj what) {
        auto k = res.getKey(kind);
        k      = k.isDictionary() ? k.shallowCopy() : Obj::newDictionary();
        k.replaceKey(name, what);
        res.replaceKey(kind, k);
    }

    std::string unseen(QPDF& to, Obj res, const Words& words, double high) {
        const auto h = Plate::hidden(words, high);
        for (size_t i = 0; i < h.fonts.size(); ++i) {
            auto font = Obj::parse("<< /Type /Font /Subtype /Type3 /FontBBox [0 -200 500 800] /FontMatrix [0.001 0 0 0.001 0 0] /FirstChar 0 >>");
            std::string names = "[ 0", widths = "[";
            for (int k = 0; k < h.fonts[i].letters; ++k) { names += " /e"; widths += " 500"; }
            font.replaceKey("/LastChar", Obj::newInteger(h.fonts[i].letters - 1));
            font.replaceKey("/Widths", Obj::parse(widths + " ]"));
            font.replaceKey("/Resources", Obj::newDictionary());
            auto procs = Obj::newDictionary();
            procs.replaceKey("/e", to.newStream("500 0 0 -200 500 800 d1\n"));
            font.replaceKey("/CharProcs", procs);
            font.replaceKey("/Encoding", Obj::parse("<< /Type /Encoding /Differences " + names + " ] >>"));
            font.replaceKey("/ToUnicode", to.newStream(h.fonts[i].map));
            give(res, "/Font", "/PrismT" + std::to_string(i), to.makeIndirectObject(font));
        }
        return h.content;
    }

    // What pointed to pages that are gone goes too: what is left of them must not stay in the file.
    struct Broom {
        QPDF&                 pdf;
        std::set<QPDFObjGen>  dead, widgets;
        bool isDead(Obj o) const { return o.isIndirect() && dead.count(o.getObjGen()); }
        Obj  target(Obj item) {
            auto to = item.getKey("/Dest");
            if (to.isNull() && item.getKey("/A").isDictionary()) {
                const auto a = item.getKey("/A");
                if (!a.getKey("/S").isNameAndEquals("/GoTo"))
                    return Obj::newNull();
                to = a.getKey("/D");
            }
            if (to.isString() || to.isName()) {
                Obj found = Obj::newNull();
                if (to.isName()) {
                    if (const auto old = pdf.getRoot().getKey("/Dests"); old.isDictionary()) found = old.getKey(to.getName());
                } else if (const auto names = pdf.getRoot().getKey("/Names"); names.isDictionary() && names.getKey("/Dests").isDictionary())
                    QPDFNameTreeObjectHelper(names.getKey("/Dests"), pdf).findObject(to.getUTF8Value(), found);
                to = found.isDictionary() ? found.getKey("/D") : found;
            }
            return to.isArray() && to.getArrayNItems() > 0 ? to.getArrayItem(0) : Obj::newNull();
        }
        int branch(Obj parent, int depth, std::set<QPDFObjGen>& seen) { // returns how many are left below
            std::vector<Obj> left;
            for (auto i = parent.getKey("/First"); i.isDictionary() && depth < 40; i = i.getKey("/Next")) {
                if (i.isIndirect() && !seen.insert(i.getObjGen()).second)
                    break;
                const int  below = branch(i, depth + 1, seen);
                const bool gone  = isDead(target(i));
                if (gone && !below)
                    continue;
                if (gone) { i.removeKey("/Dest"); i.removeKey("/A"); }
                left.push_back(i);
            }
            for (const auto* k : {"/First", "/Last"})
                parent.removeKey(k);
            for (size_t k = 0; k < left.size(); ++k) {
                k ? left[k].replaceKey("/Prev", left[k - 1]) : left[k].removeKey("/Prev");
                k + 1 < left.size() ? left[k].replaceKey("/Next", left[k + 1]) : left[k].removeKey("/Next");
            }
            if (left.empty())
                parent.removeKey("/Count");
            else {
                parent.replaceKey("/First", left.front());
                parent.replaceKey("/Last", left.back());
                const auto c = parent.getKey("/Count");
                parent.replaceKey("/Count", Obj::newInteger(c.isInteger() && c.getIntValue() < 0 ? -int(left.size()) : int(left.size())));
            }
            return int(left.size());
        }
        bool fields(Obj list, int depth) {                     // true: something is left
            if (!list.isArray() || depth > 40)
                return true;
            for (int i = list.getArrayNItems() - 1; i >= 0; --i) {
                auto       f    = list.getArrayItem(i);
                const bool gone = f.isIndirect() && widgets.count(f.getObjGen());
                if (gone || (f.isDictionary() && f.getKey("/Kids").isArray() && !fields(f.getKey("/Kids"), depth + 1)))
                    list.eraseItem(i);
            }
            return list.getArrayNItems() > 0;
        }
        void sweep(bool sealed) {
            auto root = pdf.getRoot();
            if (!dead.empty())
                if (auto o = root.getKey("/Outlines"); o.isDictionary()) {
                    std::set<QPDFObjGen> seen;
                    if (!branch(o, 0, seen))
                        root.removeKey("/Outlines");
                }
            if (auto form = root.getKey("/AcroForm"); form.isDictionary() && !widgets.empty()) {
                fields(form.getKey("/Fields"), 0);
                form.removeKey("/XFA");                        // says the same in its own words
                form.removeKey("/CO");
            }
            if (!dead.empty() || sealed)                       // the tree for screen readers may hold the words themselves
                root.removeKey("/StructTreeRoot");
            for (const auto& set : {widgets, dead})
                for (const auto& og : set)
                    pdf.replaceObject(og, Obj::newNull());
        }
        void widgetsOf(Obj page) {
            const auto all = page.getKey("/Annots");
            for (int i = 0; all.isArray() && i < all.getArrayNItems(); ++i)
                if (const auto a = all.getArrayItem(i); a.isIndirect() && a.isDictionary() && a.getKey("/Subtype").isNameAndEquals("/Widget"))
                    widgets.insert(a.getObjGen());
        }
    };

    // Pictures larger than the page can show are made smaller, the rest is coded again if that saves something.
    void press(QPDF& pdf, int dpi, int quality, const Progress& progress, const Stop& stop) {
        std::set<QPDFObjGen> done;
        auto                 pages = QPDFPageDocumentHelper(pdf).getAllPages();
        size_t               n     = 0;
        for (auto& page : pages) {
            if (progress) progress(0.6 * double(n++) / double(pages.size()));
            const auto f = frameOf(page);
            const int  most = std::max(16, int(std::ceil(std::max(f.wide(), f.high()) / 72 * dpi)));
            page.forEachImage(true, [&](Obj& o, Obj&, std::string const&) {
                if (stop && stop()) throw Enough{};
                if (!o.isStream() || !done.insert(o.getObjGen()).second)
                    return;
                auto       d = o.getDict();
                const int  w = int(value(d.getKey("/Width"))), h = int(value(d.getKey("/Height")));
                auto       space = d.getKey("/ColorSpace");
                int        parts = 0;
                if (space.isNameAndEquals("/DeviceRGB")) parts = 3;
                else if (space.isNameAndEquals("/DeviceGray")) parts = 1;
                else if (space.isArray() && space.getArrayNItems() > 1 && space.getArrayItem(0).isNameAndEquals("/ICCBased") && space.getArrayItem(1).isStream()) parts = int(value(space.getArrayItem(1).getDict().getKey("/N")));
                else if (space.isArray() && space.getArrayNItems() > 0 && (space.getArrayItem(0).isNameAndEquals("/CalRGB") || space.getArrayItem(0).isNameAndEquals("/CalGray"))) parts = space.getArrayItem(0).isNameAndEquals("/CalRGB") ? 3 : 1;
                if ((parts != 1 && parts != 3) || value(d.getKey("/BitsPerComponent")) != 8 || w < 32 || h < 32 || qint64(w) * h > 150'000'000 || !d.getKey("/Decode").isNull())
                    return;
                const auto rawSize = o.getRawStreamData()->getSize();
                if (rawSize < 6000)
                    return;
                QImage image;
                const auto filter = d.getKey("/Filter");
                if (filter.isNameAndEquals("/DCTDecode")) {
                    const auto b = o.getRawStreamData();
                    image = QImage::fromData(reinterpret_cast<const uchar*>(b->getBuffer()), int(b->getSize()), "JPEG");
                } else {
                    std::shared_ptr<Buffer> b;
                    try { b = o.getStreamData(qpdf_dl_all); } catch (const std::exception&) { return; } // a coding that qpdf does not know, such as JPEG 2000
                    if (b->getSize() < size_t(w) * size_t(h) * size_t(parts))
                        return;
                    image = QImage(b->getBuffer(), w, h, qsizetype(w) * parts, parts == 3 ? QImage::Format_RGB888 : QImage::Format_Grayscale8).copy();
                }
                if (image.isNull() || image.size() != QSize(w, h))
                    return;
                if (std::max(w, h) > most)
                    image = image.scaled(most, most, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                QByteArray jpeg;
                QBuffer    out(&jpeg);
                out.open(QIODevice::WriteOnly);
                image.convertToFormat(parts == 3 ? QImage::Format_RGB888 : QImage::Format_Grayscale8).save(&out, "JPEG", quality);
                if (jpeg.isEmpty() || size_t(jpeg.size()) > rawSize * 9 / 10)
                    return;
                o.replaceStreamData(bytes(jpeg), Obj::newName("/DCTDecode"), Obj::newNull());
                d.replaceKey("/Width", Obj::newInteger(image.width()));
                d.replaceKey("/Height", Obj::newInteger(image.height()));
                d.removeKey("/DecodeParms");
            });
            for (const auto* k : {"/Thumb", "/PieceInfo"})
                page.getObjectHandle().removeKey(k);
        }
        pdf.getRoot().removeKey("/PieceInfo");
    }

    void build(const Order& order, const std::function<void(QPDF&)>& finish, const Progress& progress, const Stop& stop) {
        const auto look = [&](double done) { if (stop && stop()) throw Enough{}; if (progress) progress(done); };
        std::vector<std::unique_ptr<QPDF>> all;
        std::vector<Alive>                 plates;
        for (const auto& s : order.sources)
            all.push_back(load(s.bytes, s.password));
        std::unique_ptr<QPDF> fresh;
        if (all.empty()) {
            fresh = std::make_unique<QPDF>();
            fresh->emptyPDF();
        }
        QPDF& pdf = all.empty() ? *fresh : *all[0];
        std::vector<std::vector<QPDFPageObjectHelper>> pages;
        for (auto& q : all) {
            QPDFPageDocumentHelper h(*q);
            h.pushInheritedAttributesToPage();
            pages.push_back(h.getAllPages());
        }
        QPDFPageDocumentHelper        book(pdf);
        std::map<size_t, std::unique_ptr<QPDFAcroFormDocumentHelper>> forms;
        const auto formOf = [&](size_t i) -> QPDFAcroFormDocumentHelper& { auto& f = forms[i]; if (!f) f = std::make_unique<QPDFAcroFormDocumentHelper>(all.empty() ? pdf : *all[i]); return *f; };

        // First the pages in their order, then what is on them.
        const auto old  = all.empty() ? std::vector<QPDFPageObjectHelper>() : pages[0];
        bool       same = old.size() == size_t(order.sheets.size());
        for (qsizetype i = 0; same && i < order.sheets.size(); ++i)
            same = order.sheets[i].source == 0 && order.sheets[i].page == int(i);
        std::vector<Obj> now;
        std::set<QPDFObjGen> used;
        if (same) {
            for (auto p : old) {
                now.push_back(p.getObjectHandle());
                used.insert(p.getObjectHandle().getObjGen());
            }
        } else {
            for (auto p : old)
                book.removePage(p);
            std::set<std::pair<int, int>> taken;
            for (const auto& s : order.sheets) {
                look(0.02);
                if (s.source < 0) {
                    auto page = Obj::parse("<< /Type /Page /Resources << >> >>");
                    page.replaceKey("/MediaBox", rect(QRectF(QPointF(), s.size)));
                    page.replaceKey("/Contents", pdf.newStream(""));
                    page = pdf.makeIndirectObject(page);
                    book.addPage(page, false);
                } else {
                    if (size_t(s.source) >= pages.size() || s.page < 0 || size_t(s.page) >= pages[size_t(s.source)].size())
                        throw Trouble("A page is missing from its file.");
                    auto       from  = pages[size_t(s.source)][size_t(s.page)];
                    const bool first = taken.insert({s.source, s.page}).second;
                    auto       page  = first ? from : from.shallowCopyPage();
                    book.addPage(page, false);
                    const auto placed = book.getAllPages().back().getObjectHandle();
                    if (s.source == 0 && first)
                        used.insert(placed.getObjGen());
                    else if (from.getObjectHandle().getKey("/Annots").isArray()) {
                        auto to = placed;
                        to.removeKey("/Annots");
                        formOf(0).fixCopiedAnnotations(to, from.getObjectHandle(), formOf(size_t(s.source)));
                    }
                }
                now.push_back(book.getAllPages().back().getObjectHandle());
            }
        }
        Broom broom{pdf, {}, {}};
        for (auto p : old)
            if (!used.count(p.getObjectHandle().getObjGen())) {
                broom.dead.insert(p.getObjectHandle().getObjGen());
                broom.widgetsOf(p.getObjectHandle());
            }

        bool sealed = false;
        for (qsizetype i = 0; i < order.sheets.size(); ++i) {
            look(0.05 + 0.6 * double(i) / double(order.sheets.size()));
            const auto&          s    = order.sheets[i];
            QPDFPageObjectHelper page(now[size_t(i)]);
            auto                 obj  = now[size_t(i)];
            const auto           f    = frameOf(page);
            const double         high = f.high();
            const auto           whole = QRectF(0, 0, f.wide(), high);
            std::string          before, behind;
            if (s.sealed) {
                sealed = true;
                broom.widgetsOf(obj);
                for (const auto* k : {"/Thumb", "/PieceInfo", "/Metadata", "/AA", "/B", "/StructParents", "/Group", "/LastModified"})
                    obj.removeKey(k);
                obj.replaceKey("/Resources", Obj::newDictionary());
                obj.replaceKey("/Contents", pdf.newStream(""));
            }
            // Notes that are taken away, by their place in the list; what hangs on them goes too.
            if (auto notes = obj.getKey("/Annots"); notes.isArray() && (!s.gone.isEmpty() || s.sealed)) {
                auto                 left = Obj::newArray();
                std::set<QPDFObjGen> gone;
                const auto           goes = [&](int k, Obj a) {
                    if (s.gone.contains(QString::number(s.page) + ':' + QString::number(k)))
                        return true;
                    if (!s.sealed || !a.isDictionary())
                        return false;
                    const auto r = f.seen(rect(a.getKey("/Rect")));
                    return a.getKey("/Subtype").isNameAndEquals("/Widget") || std::any_of(s.seals.begin(), s.seals.end(), [&](const QRectF& q) { return q.intersects(r); });
                };
                for (int k = 0; k < notes.getArrayNItems(); ++k)
                    if (auto a = notes.getArrayItem(k); goes(k, a) && a.isIndirect())
                        gone.insert(a.getObjGen());
                for (int k = 0; k < notes.getArrayNItems(); ++k) {
                    auto       a = notes.getArrayItem(k);
                    const bool popup = a.isDictionary() && a.getKey("/Subtype").isNameAndEquals("/Popup") && a.getKey("/Parent").isIndirect() && gone.count(a.getKey("/Parent").getObjGen());
                    if (!goes(k, a) && !popup)
                        left.appendItem(a);
                }
                left.getArrayNItems() ? obj.replaceKey("/Annots", left) : obj.removeKey("/Annots");
                for (const auto& og : gone)                    // whatever else still points there finds nothing
                    if (!broom.widgets.count(og))
                        pdf.replaceObject(og, Obj::newNull());
            }
            const bool pictured = !s.image.isNull() || !s.jpeg.isEmpty();
            if (pictured || !s.burnt.isEmpty() || (s.words && !s.words->empty())) {
                auto res = resources(page);
                if (pictured) {
                    const auto at = s.imageAt.isEmpty() ? whole : s.imageAt;
                    give(res, "/XObject", "/PrismPage", pictureOf(pdf, s.image, s.jpeg));
                    before += "q " + num(at.width()) + " 0 0 " + num(at.height()) + ' ' + num(at.left()) + ' ' + num(high - at.bottom()) + " cm /PrismPage Do Q\n";
                }
                if (s.words && !s.words->empty())
                    behind += unseen(pdf, res, *s.words, high);
                if (!s.burnt.isEmpty()) {
                    const auto set = Plate::together(s.burnt, whole, [&](const QRectF& a, double scale) { return order.below ? order.below(int(i), a, scale) : QImage(); });
                    auto       forms_ = formsOf(pdf, set, plates);
                    for (size_t k = 0; k < forms_.size(); ++k) {
                        const auto name = "/PrismB" + std::to_string(k) + QByteArray::number(qint64(qHash(QByteArray::fromStdString(obj.getObjGen().unparse()))) & 0xffff, 16).toStdString();
                        give(res, "/XObject", name, set.cells[qsizetype(k)].multiply ? shining(pdf, forms_[k]) : forms_[k]);
                        behind += "q 1 0 0 1 0 " + num(high - set.cells[qsizetype(k)].area.height()) + " cm " + name + " Do Q\n";
                    }
                }
                page.addPageContents(pdf.newStream("q\n"), true);
                page.addPageContents(pdf.newStream("\nQ\nq " + f.up() + " cm\n" + before + behind + "Q\n"), false);
            }
            if (!s.marks.isEmpty()) {
                const auto set   = Plate::each(s.marks, whole, [&](const QRectF& a, double scale) { return order.below ? order.below(int(i), a, scale) : QImage(); });
                const auto forms_ = formsOf(pdf, set, plates);
                auto       notes = obj.getKey("/Annots");
                notes            = notes.isArray() ? notes.shallowCopy() : Obj::newArray();
                const auto later = after(s);
                for (size_t k = 0; k < forms_.size(); ++k) {
                    auto a = annotation(pdf, s.marks[qsizetype(k)], forms_[k], set.cells[qsizetype(k)], f, later);
                    a.replaceKey("/P", obj);
                    notes.appendItem(a);
                }
                obj.replaceKey("/Annots", notes);
            }
            if (!s.crop.isEmpty() && s.crop != QRectF(QPointF(), s.size)) {
                obj.replaceKey("/CropBox", rect(f.user(s.crop & whole)));
                for (const auto* k : {"/TrimBox", "/ArtBox", "/BleedBox"})
                    obj.removeKey(k);
            }
            if (s.turn % 4)
                obj.replaceKey("/Rotate", Obj::newInteger((((f.turn + s.turn) % 4 + 4) % 4) * 90));
        }
        broom.sweep(sealed);

        auto root = pdf.getRoot();
        if (order.tells || order.forgets) {
            auto info = pdf.getTrailer().getKey("/Info");
            if (!info.isDictionary() || order.forgets) {
                info = pdf.makeIndirectObject(Obj::newDictionary());
                pdf.getTrailer().replaceKey("/Info", info);
            }
            if (order.tells) {
                const std::pair<const char*, const QString&> facts[] = {{"/Title", order.title}, {"/Author", order.author}, {"/Subject", order.subject}, {"/Keywords", order.keywords}};
                for (const auto& [k, v] : facts)
                    v.isEmpty() ? info.removeKey(k) : info.replaceKey(k, text(v));
            }
            if (!order.forgets)
                info.replaceKey("/ModDate", Obj::newString(date(QDateTime()).toStdString()));
            root.removeKey("/Metadata");                       // XMP says the same once more, and would now be wrong
            if (order.forgets)
                root.removeKey("/PieceInfo");
        }
        if (order.squeeze)
            press(pdf, order.dpi, order.quality, [&](double d) { look(0.65 + d * 0.25); }, stop);
        look(0.92);
        finish(pdf);
    }

    void prepare(QPDFWriter& w, const Order& order, const Progress& progress, const Stop& stop) {
        w.setObjectStreamMode(qpdf_o_generate);
        w.setCompressStreams(true);
        w.setDecodeLevel(qpdf_dl_generalized);
        if (order.squeeze) {
            Pl_Flate::setCompressionLevel(9);
            w.setRecompressFlate(true);
        }
        w.setNewlineBeforeEndstream(false);
        if (order.locking == Order::Remove)
            w.setPreserveEncryption(false);
        else if (order.locking == Order::Set && order.lock.set) {
            const auto open = order.lock.open.toUtf8(), owner = (order.lock.owner.isEmpty() ? order.lock.open : order.lock.owner).toUtf8();
            const auto& l   = order.lock;
            w.setR6EncryptionParameters(open.constData(), owner.constData(), true, l.copy, l.change, l.change, l.change, l.change, l.print ? qpdf_r3p_full : qpdf_r3p_none, true); // AES with 256 bits
        }
        w.registerProgressReporter(std::make_shared<QPDFWriter::FunctionProgressReporter>([progress, stop](int percent) {
            if (stop && stop()) throw Enough{};
            if (progress) progress(0.92 + percent * 0.0008);
        }));
    }
    Trouble told(const std::exception& e) {
        if (const auto* q = dynamic_cast<const QPDFExc*>(&e); q && q->getErrorCode() == qpdf_e_password)
            return Trouble("The password is incorrect.");
        const auto what = QString::fromLocal8Bit(e.what());
        return Trouble(what.contains("No space left") ? QStringLiteral("The disk is full.") : "The PDF could not be written: " + what + '.');
    }
}

QList<Binder::Note> Binder::notes(const QByteArray& b, const QByteArray& password, const Stop& stop) {
    QList<Note> all;
    try {
        auto pdf = load(b, password);
        int  n   = -1;
        for (auto& page : QPDFPageDocumentHelper(*pdf).getAllPages()) {
            ++n;
            if (stop && stop())
                return {};
            const auto list = page.getObjectHandle().getKey("/Annots");
            if (!list.isArray() || all.size() > 50000)
                continue;
            const auto f = frameOf(page);
            for (int i = 0; i < list.getArrayNItems(); ++i) {
                const auto a = list.getArrayItem(i);
                if (!a.isDictionary() || !a.getKey("/Subtype").isName())
                    continue;
                const auto kind = a.getKey("/Subtype").getName();
                if (kind == "/Link" || kind == "/Widget" || kind == "/Popup" || kind == "/TrapNet" || kind == "/PrinterMark" || (value(a.getKey("/F")) && int(value(a.getKey("/F"))) & 2))
                    continue;
                Note       one;
                const auto at = rect(a.getKey("/Rect"));
                one.ref    = QString::number(n) + ':' + QString::number(i);
                one.page   = n;
                one.kind   = QString::fromStdString(kind.substr(1));
                one.box    = f.seen(at);
                one.text   = said(a.getKey("/Contents"));
                one.author = said(a.getKey("/T"));
                one.when   = date(said(a.getKey("/M")));
                one.colour = colour(a.getKey("/C"));
                try {
                    one.mark = ours(a, at, one.text);
                    one.ours = one.mark.has_value();
                    if (!one.ours)
                        one.mark = understood(a, kind, f, one);
                } catch (const std::exception&) {              // one that is broken is only shown
                }
                all << one;
            }
        }
    } catch (const std::exception&) {
    }
    return all;
}

void Binder::write(const Order& order, const QString& path, const Progress& progress, const Stop& stop) {
    try {
        build(order, [&](QPDF& pdf) {
            QPDFWriter w(pdf, path.toLocal8Bit().constData());
            prepare(w, order, progress, stop);
            w.write();
        }, progress, stop);
    } catch (const Enough&) {
        throw Trouble(QString());                              // no words: the user knows
    } catch (const Trouble&) {
        throw;
    } catch (const std::exception& e) {
        throw told(e);
    }
}
QByteArray Binder::write(const Order& order, const Progress& progress, const Stop& stop) {
    QByteArray out;
    try {
        build(order, [&](QPDF& pdf) {
            QPDFWriter w(pdf);
            w.setOutputMemory();
            prepare(w, order, progress, stop);
            w.write();
            const auto b = w.getBufferSharedPointer();
            out          = QByteArray(reinterpret_cast<const char*>(b->getBuffer()), qsizetype(b->getSize()));
        }, progress, stop);
    } catch (const Enough&) {
        throw Trouble(QString());
    } catch (const Trouble&) {
        throw;
    } catch (const std::exception& e) {
        throw told(e);
    }
    return out;
}

QByteArray Binder::impose(const QByteArray& b, const QByteArray& password, const QSizeF& paper, const QList<QList<Place>>& sheets, bool frames, const Stop& stop) {
    try {
        auto from = load(b, password);
        QPDFPageDocumentHelper old(*from);
        old.pushInheritedAttributesToPage();
        old.flattenAnnotations(4);                             // what is printed becomes part of the page
        auto pages = old.getAllPages();
        QPDF to;
        to.emptyPDF();
        QPDFPageDocumentHelper book(to);
        std::map<int, Obj>     forms;
        for (const auto& s : sheets) {
            if (stop && stop()) throw Enough{};
            auto page = Obj::parse("<< /Type /Page /Resources << /XObject << >> >> >>");
            page.replaceKey("/MediaBox", rect(QRectF(QPointF(), paper)));
            auto        objects = page.getKey("/Resources").getKey("/XObject");
            std::string content;
            for (const auto& c : s) {
                if (c.page < 0 || size_t(c.page) >= pages.size())
                    continue;
                if (!forms.count(c.page))
                    forms.emplace(c.page, to.copyForeignObject(pages[size_t(c.page)].getFormXObjectForPage()));
                const auto   f = frameOf(pages[size_t(c.page)]);
                const double k = std::min(c.cell.width() / f.wide(), c.cell.height() / f.high());
                const QRectF at(c.cell.center() - QPointF(f.wide(), f.high()) * k / 2, QSizeF(f.wide(), f.high()) * k);
                const auto   name = "/P" + std::to_string(c.page);
                objects.replaceKey(name, forms.at(c.page));
                // The form is turned upright by its own matrix: where that puts it has to be taken off again.
                const auto   box = rect(forms.at(c.page).getDict().getKey("/BBox"));
                const auto   m   = forms.at(c.page).getDict().getKey("/Matrix");
                double       v[6] = {1, 0, 0, 1, 0, 0};
                for (int i = 0; m.isArray() && i < 6 && i < m.getArrayNItems(); ++i) v[i] = value(m.getArrayItem(i));
                const auto shown = QTransform(v[0], v[1], v[2], v[3], v[4], v[5]).mapRect(box);
                const double sx = at.width() / shown.width(), sy = at.height() / shown.height();
                content += "q " + num(sx) + " 0 0 " + num(sy) + ' ' + num(at.left() - shown.left() * sx) + ' ' + num(paper.height() - at.bottom() - shown.top() * sy) + " cm " + name + " Do Q\n";
                if (frames)
                    content += "q 0.5 w 0.6 G " + num(at.left()) + ' ' + num(paper.height() - at.bottom()) + ' ' + num(at.width()) + ' ' + num(at.height()) + " re S Q\n";
            }
            page.replaceKey("/Contents", to.newStream(content));
            book.addPage(to.makeIndirectObject(page), false);
        }
        QPDFWriter w(to);
        w.setOutputMemory();
        w.write();
        const auto out = w.getBufferSharedPointer();
        return {reinterpret_cast<const char*>(out->getBuffer()), qsizetype(out->getSize())};
    } catch (const Enough&) {
        throw Trouble(QString());
    } catch (const std::exception& e) {
        throw told(e);
    }
}

bool Binder::holds(const QByteArray& b, const QByteArray& password, const QByteArray& what) {
    if (b.contains(what))
        return true;
    auto       pdf  = load(b, password);
    const auto need = what.toStdString();
    const std::function<bool(Obj, int)> in = [&](Obj o, int depth) {
        if (o.isString())
            return o.getStringValue().find(need) != std::string::npos || o.getUTF8Value().find(need) != std::string::npos;
        if (depth > 60 || (depth && o.isIndirect()))
            return false;
        if (o.isArray())
            for (auto& i : o.getArrayAsVector())
                if (in(i, depth + 1)) return true;
        if (o.isStream()) {
            try {
                const auto s = o.getStreamData(qpdf_dl_all);
                if (std::string(reinterpret_cast<const char*>(s->getBuffer()), s->getSize()).find(need) != std::string::npos) return true;
            } catch (const std::exception&) {
            }
            o = o.getDict();
        }
        if (o.isDictionary())
            for (auto& [k, v] : o.getDictAsMap())
                if (k.find(need) != std::string::npos || in(v, depth + 1)) return true;
        return false;
    };
    for (auto& o : pdf->getAllObjects())
        if (in(o, 0))
            return true;
    return in(pdf->getTrailer(), 0);
}
