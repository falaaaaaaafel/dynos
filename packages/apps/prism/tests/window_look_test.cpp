// With the graphics card: the sliders of light in its shader against the formulas, and pictures for people to look at. Only where there is
// one and PRISM_GLASS is set.
#include "Plain.hpp"
#include "Show.hpp"
#include "Stage.hpp"

class LookTest : public QObject {
    Q_OBJECT
    Stage& s;

  public:
    explicit LookTest(Stage& stage) : s(stage) {}

  private slots:
    void initTestCase() { if (!Stage::glass()) QSKIP("needs a graphics card: PRISM_GLASS=1"); }
    void cleanup() { s.stop(); QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n'))); }

    void slidersAsTheFile() {
        const auto scene = Plain::scene(700, 460);
        s.open({s.put("scene.png", encoded(scene, "png"))});
        const double dpr = s.window()->devicePixelRatio();
        const auto   grab = [&] {
            const auto   at    = s.ask("(() => { const b = space.stage.boxOf(0, Qt.rect(0, 0, 1, 1)), p = space.stage.mapToItem(null, b.x, b.y); return Qt.point(p.x, p.y) })()").toPointF() * dpr;
            auto i = s.window()->grabWindow().copy(QRect(at.toPoint(), scene.size())).convertToFormat(QImage::Format_RGB32);
            i.setDevicePixelRatio(1);
            return i;
        };
        QTRY_VERIFY(s.ask("space.stage.pageOf(0).children.length > 0").toBool());
        QTest::qWait(300);
        QCOMPARE(grab(), scene.convertToFormat(QImage::Format_RGB32)); // pixel for pixel on the screen
        double least = 1, most = 0, file = 1;
        qint64 took = 0;
        int    n    = 0;
        const auto id = s.folio()->leafAt(0);
        for (const auto& light : Plain::lights()) {
            s.folio()->preview(id, light.map());
            QTest::qWait(250);
            QElapsedTimer t;
            t.start();
            const auto seen = grab();
            took += t.nsecsElapsed();
            ++n;
            const auto slow = Plain::lit(scene, light), card = Plain::open(seen), cpu = Plain::open(Develop::lit(scene, light));
            const double same = Plain::ssim(card, slow, scene.width(), scene.height());
            if (same < 0.999) qWarning() << light.map() << same << Plain::worst(card, slow);
            least = std::min(least, same);
            most  = std::max(most, Plain::worst(card, slow));
            file  = std::min(file, Plain::ssim(card, cpu, scene.width(), scene.height()));
        }
        qInfo("shader against slow: SSIM at least %.6f (against the processor's %.6f), no part further off than %.2f of 255; a frame with reading it back %.1f ms", least, file, most, double(took) / n / 1e6);
        QVERIFY(least >= 0.999);
        QVERIFY(file >= 0.999);
        s.folio()->preview(id, {});
    }

    void document() {
        const auto file = s.put("Refraction.pdf", Show::article());
        for (const bool dark : {false, true}) {
            s.open({file}, dark);
            s.window()->resize(1200, 780);
            if (!s.ask("space.sidebar").toBool() || s.ask("space.side").toString() != "pages") s.run("side:pages");
            s.ask("space.jump(0)");
            s.run("mark-bar");
            s.settle();
            const auto pull = [&](const char* tool, double x, double y, double x2, double y2) { s.run(QString("tool:") + tool); s.pull(s.spot(0, x, y), s.spot(0, x2, y2)); };
            pull("highlight", 62, 181, 284, 212);
            pull("underline", 312, 250, 530, 262);
            pull("arrow", 330, 440, 246, 402);
            pull("loupe", 380, 300, 480, 400);
            s.run("tool:");
            s.key(Qt::Key_Escape);
            QVERIFY(!s.folio()->textOf({s.folio()->leafAt(0)}).contains("of the colours"));       // one column after the other
            QVERIFY(s.picture(dark ? "look-pdf-dark" : "look-pdf"));
            s.key(Qt::Key_P, Qt::ControlModifier);
            QTRY_VERIFY(s.ask("space.prism.printing.sheets !== null").toBool());
            s.click("2");
            QTRY_COMPARE(s.ask("space.prism.printing.sheets.count").toInt(), 2);
            QTest::qWait(500);
            QVERIFY(s.picture(dark ? "look-print-dark" : "look-print"));
            s.key(Qt::Key_Escape);
            s.settle();
            if (dark) {
                s.run("table");
                QVERIFY(s.picture("look-table-dark"));
            } else {
                s.run("squeeze");
                QTest::qWait(1200);
                QVERIFY(s.picture("look-squeeze"));
                s.key(Qt::Key_Escape);
                s.window()->resize(430, 700);
                s.settle();
                QVERIFY(s.picture("look-narrow"));
            }
            s.stop();
        }
    }
    void photograph() {
        const auto file = s.put("Morning.jpg", encoded(Show::hills(3000, 2000), "jpeg", 92));
        for (const bool dark : {true, false}) {
            s.open({file}, dark);
            s.window()->resize(1200, 780);
            s.run("light");
            s.settle();
            s.folio()->apply({s.folio()->leafAt(0)}, "light", {{"exposure", 0.3}, {"contrast", 0.35}, {"shadows", 0.4}, {"warmth", -0.2}, {"saturation", 0.25}}, "light");
            QVERIFY(s.picture(dark ? "look-light-dark" : "look-light"));
            s.run("colours");
            s.settle();
            s.click(s.spot(0, 2000, 1030));
            if (!dark) QVERIFY(s.picture("look-colour"));
            s.run("colours");
            s.run("crop");
            s.settle();
            if (dark) { s.ask("space.crop = Object.assign({}, space.crop, { x: 500, y: 300, w: 2100, h: 1400, angle: -2.5 })"); QVERIFY(s.picture("look-crop-dark")); }
            s.key(Qt::Key_Escape);
            s.stop();
        }
    }
};
int main(int argc, char** argv) { return onStage<LookTest>(argc, argv); }
#include "window_look_test.moc"
