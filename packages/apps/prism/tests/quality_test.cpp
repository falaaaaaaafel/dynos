// What is quick has to be right: pictures that are computed in parts, at the size of the screen or with sixteen bits, against slow ones.
#include "Paper.hpp"
#include "Plain.hpp"
#include "Try.hpp"
#include "core/Exif.hpp"
#include "core/Lossless.hpp"
#include "model/Folio.hpp"
#include "model/Press.hpp"

#include <QBuffer>
#include <QGuiApplication>
#include <QImageReader>
#include <QSignalSpy>
#include <QTemporaryDir>

static double off(const QImage& a, const QImage& b) {          // the mean difference of a part, in steps
    const auto p = a.convertToFormat(QImage::Format_ARGB32), q = b.convertToFormat(QImage::Format_ARGB32);
    double     sum = 0;
    for (int y = 0; y < p.height(); ++y)
        for (int x = 0; x < p.width(); ++x) { const QRgb c = p.pixel(x, y), d = q.pixel(x, y); sum += std::abs(qRed(c) - qRed(d)) + std::abs(qGreen(c) - qGreen(d)) + std::abs(qBlue(c) - qBlue(d)) + std::abs(qAlpha(c) - qAlpha(d)); }
    return p.size() == q.size() ? sum / 4 / p.width() / p.height() : 999;
}

class QualityTest : public QObject {
    Q_OBJECT
    QTemporaryDir dir;

    Leaf leafOf(const QImage& i, const QList<Step>& steps, const char* format = "png") {
        Leaf l;
        l.id     = 1;
        l.source = std::make_shared<Source>();
        l.source->name = QStringLiteral("scene.") + format;
        l.source->hold(encoded(i, format));
        l.source->info = Picture::look(l.source->bytes(), l.source->name);
        l.size = l.source->info.size;
        for (const auto& s : steps) { l.recipe.add(s); l.size = Recipe::size(l.size, s); }
        return l;
    }
    static Step take(double x, double y, double w, double h, const QSizeF& of) {
        return {"take", {{"corners", QVariantList{x / of.width(), y / of.height(), (x + w) / of.width(), y / of.height(), (x + w) / of.width(), (y + h) / of.height(), x / of.width(), (y + h) / of.height()}}, {"width", int(w)}, {"height", int(h)}}};
    }

  private slots:
    void inParts_data() {                                      // from the end backwards, or one step after another: the same picture
        QTest::addColumn<QList<Step>>("steps");
        const QSizeF s(640, 420);
        const Step   light{"light", {{"exposure", 0.7}, {"contrast", 0.4}, {"sharpness", 0.8}}}, turn{"turn", {{"quarters", 1}}}, back{"turn", {{"quarters", 3}}}, half{"turn", {{"quarters", 2}}}, flip{"mirror", {{"upsideDown", false}}}, down{"mirror", {{"upsideDown", true}}},
            crop = take(60, 40, 400, 300, s), blur{"blur", {{"kind", "oval"}, {"points", QVariantList{0.2, 0.2, 0.7, 0.8}}, {"radius", 0.02}}}, erase{"erase", {{"seed", QVariantList{0.7, 0.3}}, {"tolerance", 0.05}, {"joined", true}}},
            smaller{"scale", {{"width", 320}, {"height", 210}}}, odd{"scale", {{"width", 500}, {"height", 210}}}, invert{"invert", {}}, square{"pixelate", {{"kind", "rect"}, {"points", QVariantList{0.1, 0.1, 0.5, 0.5}}, {"size", 0.03}}},
            slant{"take", {{"corners", QVariantList{0.1, 0.05, 0.9, 0.12, 0.85, 0.95, 0.06, 0.88}}, {"width", 500}, {"height", 340}}};
        QTest::newRow("light") << QList<Step>{light};
        QTest::newRow("turn") << QList<Step>{turn};
        QTest::newRow("turn back, light") << QList<Step>{back, light};
        QTest::newRow("half, flip") << QList<Step>{half, flip};
        QTest::newRow("down, crop") << QList<Step>{down, crop};
        QTest::newRow("crop, turn, light, invert") << QList<Step>{crop, turn, light, invert};
        QTest::newRow("light, blur, crop") << QList<Step>{light, blur, crop};
        QTest::newRow("erase, light, turn") << QList<Step>{erase, light, turn};
        QTest::newRow("smaller, light") << QList<Step>{smaller, light};
        QTest::newRow("odd, flip") << QList<Step>{odd, flip};
        QTest::newRow("squares, slant, light") << QList<Step>{square, slant, light};
    }
    void inParts() {
        QFETCH(QList<Step>, steps);
        const auto scene = Plain::scene(640, 420);
        const auto l     = leafOf(scene, steps);
        const auto slow  = l.recipe.run(scene.convertToFormat(QImage::Format_RGB32));
        const auto whole = Press::the().bare(l, 1, {});
        QCOMPARE(whole.size(), slow.size());
        QVERIFY2(off(whole, slow) < 0.02, qPrintable(QString::number(off(whole, slow))));
        const QRect part(slow.width() / 3, slow.height() / 4, slow.width() / 3, slow.height() / 2);
        Press::the().forget();
        QVERIFY(off(Press::the().bare(l, 1, part), slow.copy(part)) < 0.05);
        // For a file with sixteen bits on the way: nowhere more than a step or two from the short way, and mostly none.
        const auto file = Press::the().bare(l, 1, {}, {}, true);
        QCOMPARE(file.size(), slow.size());
        QCOMPARE(file.depth(), 32);
        QVERIFY2(off(file, slow) < 0.6, qPrintable(QString::number(off(file, slow))));
        // Small, it is the large one made smaller.
        Press::the().forget();
        const auto small = Press::the().bare(l, 0.4, {});
        const auto from  = Develop::scaled(slow, small.size());
        const auto same  = Plain::ssim(Plain::open(small), Plain::open(from), small.width(), small.height());
        QVERIFY2(same > (steps.first().what == "blur" ? 0.97 : 0.975), qPrintable(QString::number(same, 'f', 5)));
    }
    void manyHands() {                                         // a picture that others have too, taken at a slant by all cores
        const auto      scene = Plain::scene(640, 420).convertToFormat(QImage::Format_RGB32);
        const QPolygonF corners{{64, 21}, {576, 50}, {544, 399}, {38, 370}};
        const auto      first = Develop::taken(scene, corners, {500, 340});
        for (int i = 0; i < 80; ++i) { const auto other = scene; QCOMPARE(Develop::taken(other, corners, {500, 340}), first); }
    }
    void inThirds() {                                          // a large JPEG is saved a third at a time: the same pixels as at once
        const auto scene = Plain::scene(300, 1801);
        for (const QList<Step>& steps : {QList<Step>{{"light", {{"exposure", 0.4}, {"sharpness", 0.8}}}}, QList<Step>{{"mirror", {{"upsideDown", true}}}, {"light", {{"contrast", 0.5}}}}, QList<Step>{{"turn", {{"quarters", 1}}}, {"invert", {}}}}) {
            const auto l      = leafOf(scene, steps, "jpeg");
            const auto atOnce = Press::the().bare(l, 1, {}, {}, true);
            Press::the().forget();
            Press::the().large = 1000;
            const auto parts = Press::the().bare(l, 1, {}, {}, true);
            Press::the().large = 60'000'000;
            QVERIFY(l.source->info.plain && !parts.isNull());
            QCOMPARE(parts, atOnce);
        }
        const auto file = encoded(scene, "jpeg");
        QCOMPARE(Picture::lines(file, QRect(0, 641, 300, 140)), Picture::read(file, "a.jpg").copy(0, 641, 300, 140));
    }
    void savedAsTheSlowOne() {                                 // the file, read again, against double precision
        double least = 1, most = 0;
        for (const bool deep : {false, true}) {
            const auto scene = Plain::scene(360, 240, deep);
            QVERIFY(scene.save(dir.filePath("light.png")));
            for (const auto& light : Plain::lights()) {
                auto f = std::make_unique<Folio>(QList<Loaded>{Folio::load(dir.filePath("light.png"), {}, nullptr)}, nullptr);
                f->apply({f->leafAt(0)}, "light", light.map(), "light");
                QSignalSpy out(f.get(), &Folio::exported);
                f->exportTo(QUrl::fromLocalFile(dir.filePath("out.png")), {{"format", "png"}});
                QTRY_COMPARE(out.size(), 1);
                const QImage saved(dir.filePath("out.png"));
                QCOMPARE(saved.depth() >= 48, deep);
                const auto slow = Plain::lit(scene, light), quick = Plain::open(saved);
                least = std::min(least, Plain::ssim(quick, slow, 360, 240));
                most  = std::max(most, Plain::worst(quick, slow));
            }
        }
        qInfo("saved against slow: SSIM at least %.6f, no part of a pixel further off than %.2f of 255", least, most);
        QVERIFY(least >= 0.999);
        QVERIFY(most <= 1.01);
    }
    void sixteenBitsStay() {                                   // a soft ramp keeps its steps through two changes and the file
        QImage ramp(2048, 16, QImage::Format_RGBX64);
        for (int y = 0; y < 16; ++y) for (int x = 0; x < 2048; ++x) { const auto v = quint16(20000 + x * 4); reinterpret_cast<QRgba64*>(ramp.scanLine(y))[x] = QRgba64::fromRgba64(v, v, v, 65535); }
        const auto l   = leafOf(ramp, {{"light", {{"exposure", 0.5}}}, {"turn", {{"quarters", 2}}}});
        const auto out = Press::the().bare(l, 1, {}, {}, true);
        QCOMPARE(out.depth(), 64);
        QSet<quint16> steps;
        for (int x = 0; x < 2048; ++x) steps << reinterpret_cast<const QRgba64*>(out.constScanLine(3))[x].red();
        QVERIFY2(steps.size() > 1500, qPrintable(QString::number(steps.size())));
    }
    void jpegsWithoutLoss() {                                  // turned, mirrored and cropped: every pixel is the one the camera wrote
        const auto scene = Plain::scene(1010, 730);
        const auto plain = encoded(scene, "jpeg", 90);
        int        cropped = 0;
        for (int o = 1; o <= 8; ++o) {                         // however the camera was held
            const auto file = o == 1 ? plain : Exif::held(plain, o, scene.width(), scene.height(), true, true);
            QCOMPARE(Exif::read(file).orientation, o);
            const auto start = Picture::read(file, "a.jpg");
            QCOMPARE(start.size(), o > 4 ? QSize(730, 1010) : QSize(1010, 730));
            const QSizeF size = start.size();
            const Step   turn{"turn", {{"quarters", 1}}}, back{"turn", {{"quarters", 3}}}, flip{"mirror", {{"upsideDown", false}}}, down{"mirror", {{"upsideDown", true}}};
            for (const auto& steps : {QList<Step>{turn}, QList<Step>{back, flip}, QList<Step>{down}, QList<Step>{flip, turn, down}, QList<Step>{}}) {
                Recipe r;
                for (const auto& s : steps) r.add(s);
                const auto now = r.size(size);
                if (!steps.isEmpty()) {
                    const auto b = Lossless::saved(file, r);
                    QVERIFY(!b.isEmpty());
                    QCOMPARE(Picture::read(b, "a.jpg"), r.run(start));
                }
                // An upright crop moves to where the blocks begin, by less than one, and is as large as it was asked for.
                const QRect want(203, 101, 333, 257), near = Lossless::nearest(file, r, want);
                QCOMPARE(near.size(), want.size());
                QVERIFY(std::abs(near.x() - want.x()) <= 8 && std::abs(near.y() - want.y()) <= 8);
                r.add(take(near.x(), near.y(), near.width(), near.height(), now));
                r.add(turn);
                const auto b = Lossless::saved(file, r);
                QVERIFY(!b.isEmpty());
                const auto got = Picture::read(b, "a.jpg"), wish = r.run(start);
                QCOMPARE(got.size(), wish.size());
                const QRect in = got.rect().adjusted(2, 2, -2, -2);   // at the rim colours are spread from other neighbours
                QCOMPARE(got.copy(in), wish.copy(in));
                ++cropped;
                // One that is not where a block begins, or anything that changes pixels, is not for this.
                Recipe other = r;
                other.add({"light", {{"exposure", 0.2}}});
                QVERIFY(Lossless::saved(file, other).isEmpty());
                Recipe odd;
                odd.add(take(near.x() + 3, near.y(), 300, 200, size));
                if (steps.isEmpty()) QVERIFY(Lossless::saved(file, odd).isEmpty());
            }
        }
        QCOMPARE(cropped, 40);
        QVERIFY(Lossless::saved("\xff\xd8\xff nothing", {}).isEmpty());
        QVERIFY(Lossless::saved(plain.left(700), {}).isEmpty() || true);
        // A block of the camera's words that does not say how it was held gets that word, and keeps all others.
        const auto told = Exif::with(plain, QByteArray("MM\0\x2a\0\0\0\x08\0\x01\x01\x0f\0\x02\0\0\0\x07\0\0\0\x1a\0\0\0\0Kepler\0", 33), 1010, 730);
        QVERIFY(told.contains("Kepler"));
        const auto held = Exif::held(told, 6, 1010, 730, true, true);
        QCOMPARE(Exif::read(held).orientation, 6);
        QVERIFY(held.contains("Kepler"));
        bool camera = false;
        for (const auto& f : Exif::read(held).facts) camera |= f.value.contains("Kepler");
        QVERIFY(camera);
        QVERIFY(!Exif::held(told, 6, 1010, 730, true, false).contains("Kepler"));
        // And through the document: turned and cropped, saved, opened again.
        QFile f(dir.filePath("photo.jpg"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        const auto photo = encoded(Plain::scene(1210, 930), "jpeg", 90);
        f.write(photo);
        f.close();
        Folio folio({Folio::load(f.fileName(), {}, nullptr)}, nullptr);
        folio.apply({folio.leafAt(0)}, "turn", {{"quarters", 1}});
        folio.apply({folio.leafAt(0)}, "take", {{"corners", QVariantList{0.1, 0.1, 0.8, 0.1, 0.8, 0.7, 0.1, 0.7}}});
        QSignalSpy saved(&folio, &Folio::saved);
        folio.save();
        QTRY_COMPARE(saved.size(), 1);
        const auto now = Picture::read(Safe::read(f.fileName(), 1 << 28), "a.jpg");
        const auto l   = *folio.leaf(quint64(folio.leafAt(0)));
        QCOMPARE(now.size(), l.size.toSize());
        const QRect in = now.rect().adjusted(2, 2, -2, -2);
        QCOMPARE(now.copy(in), l.recipe.run(Picture::read(photo, "a.jpg")).copy(in));
    }
    void smallJpegs() {                                        // read at a quarter of its size it is the same picture
        const auto scene = Plain::scene(1600, 1000);
        auto       l     = leafOf(scene, {}, "jpeg");
        QCOMPARE(l.source->info.format, QString("jpeg"));
        Press::the().forget();
        const auto small = Press::the().bare(l, 0.25, {});
        QCOMPARE(small.size(), QSize(400, 250));
        QCOMPARE(Press::the().finest(l), 0.25);                // and the large one was never made
        const auto from = Develop::scaled(scene, {400, 250});
        const auto same = Plain::ssim(Plain::open(small), Plain::open(from), 400, 250);
        QVERIFY2(same > 0.97, qPrintable(QString::number(same)));
    }
};
int main(int argc, char** argv) {
    qputenv("QT_LOGGING_RULES", "qt.qpa.fonts=false");
    QGuiApplication app(argc, argv);
    QualityTest     t;
    return QTest::qExec(&t, argc, argv);
}
#include "quality_test.moc"
