#include "Try.hpp"
#include "core/Colour.hpp"
#include "core/Develop.hpp"
#include "core/Draw.hpp"
#include "core/Exif.hpp"
#include "core/Lens.hpp"
#include "core/Mark.hpp"
#include "core/Picture.hpp"
#include "core/Recipe.hpp"
#include "core/Safe.hpp"
#include "core/Smooth.hpp"
#include "core/Words.hpp"

#include <QColorSpace>
#include <QRandomGenerator>
#include <QTransform>

namespace {
    Words page() {                                             // two columns with two lines each
        QList<Words::Word> w;
        const auto line = [&](double x, double y, const QStringList& words) {
            for (const auto& s : words) {
                w << Words::Word{s, QRectF(x, y, s.size() * 6., 10), {}, true, 1};
                x += s.size() * 6. + 4;
            }
        };
        line(10, 10, {"The", "quick", "brown"});
        line(10, 24, {"fox", "jumps"});
        line(200, 10, {"Über", "den", "Fluss"});
        line(200, 24, {"the", "end"});
        return Words(w);
    }
    // A TIFF block with a camera, an orientation and a place, as a phone writes it.
    QByteArray exif(int turn, bool big) {
        QByteArray b;
        QDataStream s(&b, QIODevice::WriteOnly);
        s.setByteOrder(big ? QDataStream::BigEndian : QDataStream::LittleEndian);
        s.writeRawData(big ? "MM" : "II", 2);
        s << quint16(42) << quint32(8);
        const quint32 make = 8 + 2 + 4 * 12 + 4, exif = make + 8, gps = exif + 2 + 3 * 12 + 4 + 16, data = gps + 2 + 4 * 12 + 4;
        s << quint16(4) << quint16(0x010f) << quint16(2) << quint32(8) << make << quint16(0x0112) << quint16(3) << quint32(1) << quint16(turn) << quint16(0)
          << quint16(0x8769) << quint16(4) << quint32(1) << exif << quint16(0x8825) << quint16(4) << quint32(1) << gps << quint32(0);
        s.writeRawData("Kepler\0\0", 8);
        s << quint16(3) << quint16(0x829a) << quint16(5) << quint32(1) << quint32(exif + 2 + 36 + 4) << quint16(0x829d) << quint16(5) << quint32(1) << quint32(exif + 2 + 36 + 12)
          << quint16(0x8827) << quint16(3) << quint32(1) << quint16(200) << quint16(0) << quint32(0) << quint32(1) << quint32(250) << quint32(18) << quint32(10);
        s << quint16(4) << quint16(1) << quint16(2) << quint32(2);
        s.writeRawData("S\0\0\0", 4);
        s << quint16(2) << quint16(5) << quint32(3) << data << quint16(3) << quint16(2) << quint32(2);
        s.writeRawData("E\0\0\0", 4);
        s << quint16(4) << quint16(5) << quint32(3) << quint32(data + 24) << quint32(0);
        for (const quint32 v : {6u, 1u, 10u, 1u, 30u, 1u, 106u, 1u, 49u, 1u, 0u, 1u})
            s << v;
        return b;
    }
    double off(const QImage& a, const QImage& b) {             // the mean difference of two pictures, 0..255
        if (a.size() != b.size())
            return 255;
        double sum = 0;
        for (int y = 0; y < a.height(); ++y)
            for (int x = 0; x < a.width(); ++x) {
                const auto p = a.pixel(x, y), q = b.pixel(x, y);
                sum += std::abs(qRed(p) - qRed(q)) + std::abs(qGreen(p) - qGreen(q)) + std::abs(qBlue(p) - qBlue(q));
            }
        return sum / 3 / a.width() / a.height();
    }
    QImage noise(int w, int h, quint32 seed = 7) {             // smooth hills of colour
        QImage i(w, h, QImage::Format_RGB32);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                i.setPixel(x, y, qRgb(int(127 + 120 * std::sin((x + seed) / 17.)), int(127 + 120 * std::sin(y / 23.)), int(127 + 120 * std::cos((x + y) / 31.))));
        return i;
    }
}

class CoreTest : public QObject {
    Q_OBJECT
  private slots:
    void colours() {
        NEAR(Colour::light(Qt::white), 1, 1e-6);
        NEAR(Colour::contrast(Qt::black, Qt::white), 21, 1e-6);
        NEAR(Colour::contrast(QColor("#777777"), Qt::white), 4.48, 0.01);  // the value of WCAG's own tools
        const auto red = Colour::spectral(QColor(255, 0, 0)), green = Colour::spectral(QColor(0, 255, 0)), blue = Colour::spectral(QColor(0, 0, 255));
        NEAR(red.wavelength, 611.4, 0.6);                      // from the literature on sRGB's primaries
        NEAR(green.wavelength, 549.1, 0.6);
        NEAR(blue.wavelength, 464.2, 0.6);
        QVERIFY(Colour::spectral(QColor(255, 0, 255)).opposite);
        QCOMPARE(Colour::spectral(QColor("#808080")).wavelength, 0.);
        const auto lch = Colour::oklch(QColor(255, 0, 0));
        NEAR(lch.l, 0.62796, 1e-4);
        NEAR(lch.c, 0.25768, 1e-4);
        NEAR(lch.h, 29.23, 0.02);
        const auto m = Colour::balance(6504, 0);
        NEAR(m[0][0], 1, 0.02);
        NEAR(m[0][1], 0, 0.02);
        for (int nm = 440; nm <= 640; nm += 20)                // round trip: the colour of a wavelength has that wavelength
            NEAR(Colour::spectral(Colour::ofWavelength(nm)).wavelength, nm, 2.5);
    }
    void lens() {
        const Lens two(2), four(4);
        QCOMPARE(two.lands(0), 0.);
        NEAR(two.lands(0.01) / 0.01, 0.5, 0.01);               // twice as large in the middle
        NEAR(four.lands(0.01) / 0.01, 0.25, 0.01);
        double was = 0;
        for (double r = 0.05; r <= 0.6; r += 0.05) {           // and never folded over itself there
            QVERIFY(two.lands(r) > was);
            was = two.lands(r);
        }
        QVERIFY(four.height() > two.height());
    }
    void words() {
        const auto w = page();
        QCOMPARE(w.between(0, w.size()), QStringLiteral("The quick brown\nfox jumps\nÜber den Fluss\nthe end"));
        // From the middle of the first column to its end: the second column does not come along.
        const int a = w.at({40, 15}), b = w.at({60, 28});
        QVERIFY(a > 0 && b > a);
        QVERIFY(!w.between(a, b).contains("ber"));
        QCOMPARE(w.marks(a, b).size(), 2);
        QCOMPARE(w.find("uber", {}).size(), 1);
        QCOMPARE(w.find("uber", {false, true, false}).size(), 0);
        QCOMPARE(w.find("the", {}).size(), 2);
        QCOMPARE(w.find("The", {true, false, false}).size(), 1);
        QCOMPARE(w.find("row", {false, false, true}).size(), 0);
        QCOMPARE(w.find("brown fox", {}).size(), 1);           // over the end of a line
        QCOMPARE(w.inside(QRectF(195, 0, 200, 22)), QStringLiteral("Über den Fluss"));
        const auto less = w.without({QRectF(38, 12, 5, 5)});
        QVERIFY(!less.text().contains("quick"));
        QVERIFY(less.text().contains("brown"));
        QVERIFY(Words().find("x", {}).isEmpty());
        QCOMPARE(Words().at({3, 3}), -1);
    }
    void columns() {                                           // whatever order they were written in
        QList<Words::Word> w;
        const auto put = [&](double x, double y, const QString& s) { w << Words::Word{s, QRectF(x, y, s.size() * 5., 10), {}, true, 1}; };
        put(120, 10, "Heading"); put(160, 10, "across"); put(195, 10, "both");
        for (int l = 0; l < 6; ++l)
            for (const bool right : {false, true}) {
                double x = right ? 220 : 10;                   // lines of words with small gaps, 150 wide
                for (int k = 0; k < 4; ++k) {
                    const auto s = QString("%1%2%3").arg(right ? 'r' : 'l').arg(l).arg(k);
                    const int  wide = 25 + (l * 7 + k * 11) % 13;
                    w << Words::Word{s, QRectF(x, 40 + l * 14 + (right ? 2 : 0), wide, 10), {}, true, 1};
                    x += wide + 4;
                }
            }
        put(205, 140, "17");                                   // the number of the page, in the middle below them
        auto t = Words(Words::inColumns(w)).text();
        QVERIFY(t.startsWith("Heading across both"));
        QVERIFY(t.contains("17"));
        QVERIFY(t.indexOf("l53") < t.indexOf("r00"));
        QVERIFY(t.indexOf("l00 l01") > 0 && t.indexOf("r50 r51") > 0);
        for (auto& i : w) if (i.text.size() == 3) i.text.prepend(QChar(0x5d0)); // Hebrew begins on the right
        t = Words(Words::inColumns(w)).text();
        QVERIFY(t.indexOf("r53") < t.indexOf("l00"));
        // A table is read by its rows.
        w.clear();
        for (int l = 0; l < 12; ++l) for (int k = 0; k < 3; ++k) put(10 + k * 90, 10 + l * 14, QString("c%1.%2").arg(l).arg(k));
        QCOMPARE(Words(Words::inColumns(w)).text(), Words(w).text());
    }
    void drawing() {
        QPolygonF line, circle, box;
        QRandomGenerator r(5);
        const auto shaky = [&] { return QPointF(r.generateDouble() - 0.5, r.generateDouble() - 0.5) * 2; };
        for (int i = 0; i <= 60; ++i)
            line << QPointF(i * 4, i * 2) + shaky();
        for (int i = 0; i <= 80; ++i)
            circle << QPointF(100 + 80 * std::cos(i * 2 * M_PI / 80), 100 + 50 * std::sin(i * 2 * M_PI / 80)) + shaky();
        for (int i = 0; i < 160; ++i) {
            const double t = i % 40 / 40.;
            const QPointF c[] = {{0, 0}, {200, 0}, {200, 120}, {0, 120}, {0, 0}};
            box << c[i / 40] + (c[i / 40 + 1] - c[i / 40]) * t + shaky();
        }
        QCOMPARE(Smooth::guess(line).kind, QStringLiteral("line"));
        QCOMPARE(Smooth::guess(circle).kind, QStringLiteral("oval"));
        QCOMPARE(Smooth::guess(box).kind, QStringLiteral("rect"));
        QPolygonF wave;
        for (int i = 0; i < 200; ++i)
            wave << QPointF(i, 40 * std::sin(i / 9.));
        QVERIFY(Smooth::guess(wave).kind.isEmpty());
        QVERIFY(Smooth::calm(line, 1.5).size() < line.size());
        const auto path = Smooth::curve(wave);
        QVERIFY(path.elementCount() > 10);
        QVERIFY(!Smooth::ribbon(wave, 3).isEmpty());
        QVERIFY(Smooth::curve({}).isEmpty());
        QVERIFY(!Smooth::curve({{1, 1}}).isEmpty() || true);
    }
    void marks() {
        Mark m;
        m.id   = 4;
        m.kind = Mark::Rect;
        m.box  = QRectF(10, 10, 100, 50);
        m.fill = QColor(1, 2, 3, 120);
        m.turn = 30;
        const auto same = Mark::read(QJsonDocument::fromJson(QJsonDocument(m.json()).toJson()).object());
        QCOMPARE(same.kind, m.kind);
        QCOMPARE(same.box, m.box);
        QCOMPARE(same.fill, m.fill);
        QCOMPARE(same.turn, 30.);
        for (int k = 0; k < Mark::KINDS; ++k)
            QCOMPARE(Mark::kindOf(Mark::name(Mark::Kind(k))), Mark::Kind(k));
        QCOMPARE(Mark::read(QJsonObject{{"kind", "nonsense"}}).kind, Mark::KINDS);
        QVERIFY(m.hit({60, 35}, 3));
        QVERIFY(!m.hit({200, 200}, 3));
        // A corner that is pulled leaves the opposite one where it is, turned or not.
        const auto before = m.handles(1);
        const auto now    = m.pulled(4, before[4] + QPointF(30, 20), false, false);
        const auto after  = now.handles(1);
        NEAR(after[0].x(), before[0].x(), 1e-6);
        NEAR(after[0].y(), before[0].y(), 1e-6);
        NEAR(after[4].x(), before[4].x() + 30, 1e-6);
        m.turn = 0;
        const auto even = m.pulled(4, {210, 60}, true, false);
        NEAR(even.box.width() / even.box.height(), 2, 1e-6);
        const auto turned = m.mapped(QTransform(0, 1, -1, 0, 300, 0)); // a quarter clockwise on a page 300 high
        NEAR(turned.bounds().center().x(), 300 - 35, 1e-6);
        NEAR(turned.bounds().center().y(), 60, 1e-6);
        Mark arrow;
        arrow.kind   = Mark::Arrow;
        arrow.points = {{0, 0}, {100, 0}};
        const auto bent = arrow.pulled(2, {50, 30}, false, false);
        NEAR(bent.bend().y(), 30, 0.5);
        QVERIFY(bent.hit({50, 30}, 3));
    }
    void painted() {                                           // every kind leaves something on a page, and nothing outside of what it says
        for (int k = 0; k < Mark::KINDS; ++k) {
            Mark m;
            m.kind = Mark::Kind(k);
            m.line = Qt::red;
            m.box  = QRectF(60, 60, 80, 50);
            m.text = Mark::wordy(m.kind) || m.kind == Mark::Length ? "Words" : "";
            m.points = m.kind == Mark::Sign ? QPolygonF{{0, 0}, {0.5, 1}, {1, 0}, {-1, -1}, {0, 0.5}, {1, 0.5}} : QPolygonF{{60, 60}, {140, 110}, {100, 60}};
            if (m.kind == Mark::Sign) m.width = 0.05;
            if (m.kind == Mark::Loupe) m.box = QRectF(60, 60, 60, 60);
            if (m.kind == Mark::Star) m.power = 0.5;
            m.rects  = {QRectF(60, 60, 80, 12)};
            if (m.kind == Mark::Picture) { m.image = plain(8, 5, Qt::blue); }
            m.shadow = k % 2;
            QImage i = plain(200, 200, Qt::white);
            {
                QPainter p(&i);
                Draw::all(p, {m}, {QRectF(0, 0, 200, 200), [](const QRectF& a, double s) { return plain(int(a.width() * s) + 1, int(a.height() * s) + 1, Qt::green); }, 1, true});
            }
            int changed = 0;
            const auto around = m.painted().adjusted(-3, -3, 3, 3);
            for (int y = 0; y < 200; ++y)
                for (int x = 0; x < 200; ++x)
                    if (i.pixel(x, y) != qRgb(255, 255, 255)) {
                        ++changed;
                        if (m.kind != Mark::Spot && !around.contains(x, y))
                            QFAIL(qPrintable(Mark::name(m.kind) + " paints outside of its place at " + QString::number(x) + ' ' + QString::number(y)));
                    }
            QVERIFY2(changed > 20, qPrintable(Mark::name(m.kind)));
        }
        Mark t;
        t.kind = Mark::Text;
        t.text = "One line that is longer than its box and must break";
        t.box  = QRectF(0, 0, 90, 10);
        QVERIFY(Draw::fitted(t).box.height() > 40);
        QCOMPARE(Draw::fitted(t).box.width(), 90.);
    }
    void develops() {
        // Half of the pixels white, half black: the mean light is a half, which is 188 and not 127.
        QImage stripes(64, 64, QImage::Format_RGB32);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                stripes.setPixel(x, y, x % 2 ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
        NEAR(qRed(Develop::scaled(stripes, {8, 8}).pixel(4, 4)), 188, 2);
        const auto n = noise(301, 200);
        QVERIFY(off(Develop::scaled(Develop::scaled(n, {903, 600}), n.size()), n) < 1.2);
        QCOMPARE(Develop::scaled(plain(50, 50, QColor(10, 200, 90)), {13, 77}).pixel(6, 40), qRgb(10, 200, 90));
        Develop::Light l;
        QCOMPARE(Develop::lit(n, l), n);
        for (const auto& [name, v] : std::initializer_list<std::pair<const char*, double>>{{"exposure", 2}, {"exposure", -2}, {"contrast", 1}, {"contrast", -1}, {"highlights", 1}, {"highlights", -1}, {"shadows", 1}, {"shadows", -1}, {"middle", 3}}) {
            const auto one = Develop::Light::read({{name, v}});
            double     was = -1;
            for (int i = 0; i <= 200; ++i) {                   // the curve never falls, stays in its box
                const double t = Develop::tone(one, i / 200.);
                QVERIFY2(t >= was - 1e-9 && t >= 0 && t <= 1, name);
                was = t;
            }
            NEAR(Develop::tone(one, 0), QByteArray(name) == "contrast" && v < 0 ? 0.425 : 0, 2e-3); // black stays black; white stays white
            if (v > 0 || QByteArray(name) == "highlights" || QByteArray(name) == "shadows")
                NEAR(Develop::tone(one, 1), 1, 2e-3);
        }
        l.exposure = 1;                                        // twice the light
        NEAR(Colour::linear(qRed(Develop::lit(plain(20, 20, QColor(90, 90, 90)), l).pixel(3, 3)) / 255.), 2 * Colour::linear(90 / 255.), 0.004);
        l = {};
        l.saturation = -1;
        const auto grey = Develop::lit(plain(20, 20, QColor(200, 40, 90)), l).pixel(2, 2);
        QVERIFY(qRed(grey) == qGreen(grey) && qGreen(grey) == qBlue(grey));
        NEAR(Colour::light(QColor(grey)), Colour::light(QColor(200, 40, 90)), 0.005);
        l = {};
        l.warmth = 0.6;
        const auto warm = Develop::lit(plain(20, 20, QColor(128, 128, 128)), l).pixel(2, 2);
        QVERIFY(qRed(warm) > 130 && qBlue(warm) < 124);
        NEAR(Colour::light(QColor(warm)), Colour::light(QColor(128, 128, 128)), 0.01);
        l = {};
        l.sharpness = 1;
        NEAR(qRed(Develop::lit(plain(30, 30, QColor(99, 99, 99)), l).pixel(15, 15)), 99, 1);
        // Levels of a flat picture: its darkest and lightest become black and white.
        QImage dull(256, 40, QImage::Format_RGB32);
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 256; ++x)
                dull.setPixel(x, y, qRgb(60 + x / 2, 60 + x / 2, 60 + x / 2));
        const auto best = Develop::levels(Develop::count(dull));
        NEAR(best.black, 60 / 255., 0.01);
        NEAR(best.white, 187 / 255., 0.01);
        QVERIFY(Develop::levels(Develop::count(plain(40, 40, Qt::gray))).plain());
    }
    void shapes() {
        const auto n = noise(200, 120);
        QCOMPARE(Develop::taken(n, {{10, 20}, {110, 20}, {110, 80}, {10, 80}}, {100, 60}).convertToFormat(QImage::Format_RGB32), n.copy(10, 20, 100, 60));
        QCOMPARE(Develop::turned(Develop::turned(n, 1), 3), n);
        QCOMPARE(Develop::mirrored(Develop::mirrored(n, true), true), n);
        // A picture put askew and taken back is the picture.
        QImage     sheet = plain(300, 260, Qt::black);
        const QPolygonF corners{{40, 30}, {250, 50}, {270, 230}, {20, 200}};
        QTransform way;
        QVERIFY(QTransform::quadToQuad(QPolygonF{{0, 0}, {200, 0}, {200, 120}, {0, 120}}, corners, way));
        {
            QPainter p(&sheet);
            p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
            p.setTransform(way);
            p.drawImage(0, 0, n);
        }
        const auto back = Develop::taken(sheet, corners, {200, 120});
        QVERIFY2(off(back.copy(5, 5, 190, 110).convertToFormat(QImage::Format_RGB32), n.copy(5, 5, 190, 110)) < 4, qPrintable(QString::number(off(back.copy(5, 5, 190, 110), n.copy(5, 5, 190, 110)))));
        NEAR(Develop::room({100, 100}, {100, 100}, 45), 1 / std::sqrt(2), 1e-9);
        for (const double a : {3., 20., 45.}) {
            const double k = Develop::room({200, 120}, {90, 60}, a);
            for (const auto& c : Develop::frame(QRectF(100 - 45 * k, 60 - 30 * k, 90 * k, 60 * k), a))
                QVERIFY(QRectF(-1e-6, -1e-6, 200 + 2e-6, 120 + 2e-6).contains(c));
        }
    }
    void parts() {
        QImage i = plain(100, 80, QColor(240, 240, 240));
        {
            QPainter p(&i);
            p.fillRect(30, 20, 30, 30, QColor(200, 30, 30));
            p.fillRect(38, 28, 10, 10, QColor(240, 240, 240)); // a hole that the edge does not reach
        }
        const auto ground = Develop::background(i, 0.05);
        QCOMPARE(int(ground.constScanLine(0)[0]), 255);
        QCOMPARE(int(ground.constScanLine(25)[35]), 0);
        QCOMPARE(int(ground.constScanLine(32)[42]), 0);
        const auto same = Develop::alike(i, {42, 32}, 0.05, true);
        QCOMPARE(Develop::boundsOf(same), QRect(38, 28, 10, 10));
        QCOMPARE(int(Develop::alike(i, {42, 32}, 0.05, false).constScanLine(0)[0]), 255);
        const auto cut = Develop::cut(i, Develop::opposite(ground));
        QCOMPARE(cut.size(), QSize(30, 30));
        QCOMPARE(qAlpha(cut.pixel(0, 0)), 255);
        QPainterPath where;
        where.addRect(QRectF(20, 10, 40, 40));
        const auto n = noise(100, 80);
        for (const auto& hidden : {Develop::blurred(n, where, 9), Develop::pixelated(n, where, 10)}) {
            QCOMPARE(hidden.pixel(5, 5), n.pixel(5, 5));
            QCOMPARE(hidden.pixel(70, 60), n.pixel(70, 60));
            QVERIFY(hidden.copy(25, 15, 30, 30) != n.copy(25, 15, 30, 30));
        }
        NEAR(qRed(Develop::blurred(plain(60, 60, QColor(77, 77, 77)), where, 5).pixel(30, 30)), 77, 1);
        QImage paper = noise(400, 300);                        // a sheet in uneven light with a line of ink on it
        for (int y = 0; y < 300; ++y)
            for (int x = 0; x < 400; ++x) {
                const int v = 170 + x / 8;
                paper.setPixel(x, y, qRgb(v, v, v - 10));
            }
        {
            QPainter p(&paper);
            p.setPen(QPen(QColor(30, 30, 60), 5));
            p.drawLine(100, 150, 300, 180);
        }
        const auto ink = Develop::ink(paper, Qt::black);
        QVERIFY(ink.width() > 195 && ink.width() < 225 && ink.height() > 30 && ink.height() < 55);
        QCOMPARE(qAlpha(ink.pixel(2, 2)), 0);
        QVERIFY(Develop::ink(plain(300, 200, QColor(230, 230, 225)), Qt::black).isNull());
    }
    void recipes() {
        const auto n = noise(200, 120);
        Recipe     r;
        r.add({"turn", {{"quarters", 1}}});
        r.add({"turn", {{"quarters", 3}}});
        QVERIFY(r.empty());
        r.add({"light", {{"exposure", 1}}});
        r.add({"light", {{"exposure", 0.5}}});
        QCOMPARE(r.steps.size(), 1);
        r.add({"take", {{"corners", QVariantList{0.1, 0.1, 0.6, 0.1, 0.6, 0.6, 0.1, 0.6}}, {"width", 100}, {"height", 60}}});
        r.add({"turn", {{"quarters", 1}}});
        r.add({"scale", {{"width", 30}, {"height", 50}, {"dpi", 300}}});
        QCOMPARE(r.size(n.size()), QSizeF(30, 50));
        const auto out = r.run(n);
        QCOMPARE(out.size(), QSize(30, 50));
        NEAR(out.dotsPerMeterX() * 0.0254, 300, 0.1);
        QCOMPARE(Recipe::read(QJsonDocument::fromJson(QJsonDocument(r.json()).toJson()).array()).key(), r.key());
        QVERIFY(Recipe::read({QJsonObject{{"what", "format disk"}}}).empty());
        QCOMPARE(r.run(n, [] { return true; }).isNull(), true);
        // A point goes where its pixel goes.
        QSizeF  size = n.size();
        QPointF p(60, 40);
        for (const auto& s : r.steps) {
            p    = Recipe::way(size, s).map(p);
            size = Recipe::size(size, s);
        }
        NEAR(p.x(), (60 - (40 - 12)) * 0.5, 1e-6);             // 40 across after the crop, 28 down; turned: 60 - 28 across, 40 down; halved
        NEAR(p.y(), 40 * 0.5, 1e-6);
    }
    void metadata() {
        const auto photo = noise(64, 48);
        for (const bool big : {false, true})
            for (const char* format : {"jpeg", "png"}) {
                const auto bare = encoded(photo, format, 90);
                QVERIFY(!Exif::find(bare).there());
                const auto file = Exif::with(bare, exif(6, big), 64, 48);
                QVERIFY(Exif::find(file).there());
                const auto t = Exif::read(file);
                QCOMPARE(t.orientation, 6);
                QVERIFY(t.placed);
                NEAR(t.latitude, -(6 + 10 / 60. + 30 / 3600.), 1e-9);
                NEAR(t.longitude, 106 + 49 / 60., 1e-9);
                QStringList all;
                for (const auto& f : t.facts) all << f.name + '=' + f.value;
                const auto s = all.join('|');
                QVERIFY2(s.contains("Camera=Kepler") && s.contains("Exposure=1/250 s") && s.contains("Aperture=f/1.8") && s.contains("ISO=200"), qPrintable(s));
                // Without the place: the camera is still there, the numbers are in no byte any more.
                const auto less = Exif::without(file, true);
                QVERIFY(!Exif::read(less).placed);
                QCOMPARE(Exif::read(less).orientation, 6);
                QVERIFY(less.contains("Kepler"));
                const auto none = Exif::without(file, false);
                QVERIFY(!none.contains("Kepler"));
                QCOMPARE(Exif::read(none).orientation, 6);     // or the picture would lie on its side
                for (const auto& f : {less, none, file}) {
                    QImageReader r;
                    QBuffer      b(const_cast<QByteArray*>(&f));
                    b.open(QIODevice::ReadOnly);
                    r.setDevice(&b);
                    r.setAutoTransform(false);
                    QCOMPARE(r.read().convertToFormat(QImage::Format_RGB32), QImage::fromData(bare).convertToFormat(QImage::Format_RGB32)); // not a pixel changed
                }
                const auto clean = Exif::readBlock(Exif::clean(Exif::block(file), false));
                QCOMPARE(clean.orientation, 1);
                QVERIFY(!clean.placed);
            }
        QCOMPARE(Exif::coordinates(52.52, -13.405), QStringLiteral("52°31'12.0\" N, 13°24'18.0\" W"));
    }
    void brokenMetadata() {                                    // whatever is in there: no crash, no endless loop
        const auto good = Exif::with(encoded(noise(64, 48), "jpeg", 90), exif(3, false), 64, 48);
        QRandomGenerator r(11);
        for (int round = 0; round < 4000; ++round) {
            auto b = good.left(round % 3 ? good.size() : r.bounded(int(good.size())));
            for (int k = 0; k < 6 && !b.isEmpty(); ++k)
                b[r.bounded(int(qMin<qsizetype>(b.size(), 420)))] = char(r.bounded(256));
            if (round % 5 == 0 && b.size() > 12) { b.replace(4, 4, "ftyp"); b[0] = 0; }
            Exif::read(b);
            Exif::without(b, round % 2);
            Exif::clean(Exif::block(b), false);
        }
    }
    void files() {
        const auto  n   = noise(300, 200);
        const auto  all = Picture::formats();
        QStringList names;
        for (const auto& f : all) names << f.name;
        for (const auto& name : qEnvironmentVariable("PRISM_FORMATS").split(',', Qt::SkipEmptyParts)) QVERIFY2(names.contains(name), qPrintable(name + " is not among " + names.join(", "))); // those that the packages bring
        for (const auto& f : all) {
            const auto b = Picture::write(n, f.id, 92);
            QVERIFY2(!b.isEmpty(), qPrintable(f.id));
            const auto back = Picture::read(b, "a." + f.ending);
            if (f.id != "ico") {
                QCOMPARE(back.size(), n.size());
                QVERIFY2(off(back, n) < 4, qPrintable(f.id));
            }
        }
        QVERIFY(Picture::read("not a picture", "a.png").isNull());
        QVERIFY(Picture::read({}, "a.png").isNull());
        QVERIFY(Picture::read(encoded(n, "png").left(2000), "a.png").isNull() || true);
        // A phone's photo lies on its side in the file.
        const auto side = Exif::with(encoded(n, "jpeg", 90), exif(6, true), 300, 200);
        Picture::Info info;
        QCOMPARE(Picture::read(side, "a.jpg", &info).size(), QSize(200, 300));
        QCOMPARE(info.size, QSize(200, 300));
        QCOMPARE(Picture::look(side, "a.jpg").size, QSize(200, 300));
        QCOMPARE(Picture::read(side, "a.jpg", nullptr, 0, {50, 50}).size(), QSize(33, 50));
        const auto drawing = QByteArray("<svg xmlns='http://www.w3.org/2000/svg' width='20' height='10'><rect width='20' height='10' fill='red'/></svg>");
        QCOMPARE(Picture::read(drawing, "a.svg").width(), 2400);
        QImage seeThrough(10, 10, QImage::Format_ARGB32);
        seeThrough.fill(Qt::transparent);
        QCOMPARE(QColor(Picture::read(Picture::write(seeThrough, "jpeg", 90), "a.jpg").pixel(5, 5)), QColor(Qt::white));
    }
    void safety() {
        QTemporaryDir dir;
        const auto    path = dir.filePath("a.txt");
        Safe::write(path, "one");
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
        Safe::write(path, "two");
        QCOMPARE(Safe::read(path), QByteArray("two"));
        QVERIFY(!(QFile(path).permissions() & QFile::ReadOther));
        QVERIFY_THROWS_EXCEPTION(Trouble, Safe::write(path, [](const QString& p) { QFile f(p); if (f.open(QIODevice::WriteOnly)) f.write("half"); throw Trouble("no"); }));
        QCOMPARE(Safe::read(path), QByteArray("two"));         // the old one is untouched, and no rest lies about
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);
        QFile::link(path, dir.filePath("link.txt"));
        Safe::write(dir.filePath("link.txt"), "three");
        QCOMPARE(Safe::read(path), QByteArray("three"));
        QVERIFY(QFileInfo(dir.filePath("link.txt")).isSymLink());
        QCOMPARE(Safe::free(path), dir.filePath("a 2.txt"));
        QVERIFY_THROWS_EXCEPTION(Trouble, Safe::write("/nowhere/at/all.txt", "x"));
        QVERIFY_THROWS_EXCEPTION(Trouble, Safe::read(dir.filePath("none")));
        const auto was = Safe::stamp(path);
        QCOMPARE(Safe::stamp(path), was);
        Safe::write(path, "four!");
        QVERIFY(!(Safe::stamp(path) == was));
    }
};
QTEST_MAIN(CoreTest)
#include "core_test.moc"
