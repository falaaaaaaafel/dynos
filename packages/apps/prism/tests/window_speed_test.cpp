// How long things take and how much memory they need, with a document of a thousand pages and a picture of a hundred million pixels. It
// makes them once in the folder PRISM_LARGE; without that it is left out.
#include "Plain.hpp"
#include "Stage.hpp"
#include "model/SheetItem.hpp"

#include <QQuickRenderTarget>
#ifdef Q_OS_MACOS
#include <mach/mach.h>
#endif

static double megabytes() {
#ifdef Q_OS_MACOS
    task_vm_info_data_t    info;
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    return task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &n) == KERN_SUCCESS ? double(info.phys_footprint) / (1 << 20) : 0;
#else
    QFile f("/proc/self/statm");
    return f.open(QIODevice::ReadOnly) ? f.readAll().split(' ').value(1).toDouble() * 4096 / (1 << 20) : 0;
#endif
}

class Pulse : public QObject {                                 // beats in the thread of the window: a gap is a time in which nothing would have moved
    QElapsedTimer m_clock;
    qint64        m_last = 0;
    void timerEvent(QTimerEvent*) override { const auto now = m_clock.nsecsElapsed(); worst = std::max(worst, double(now - m_last) / 1e6); m_last = now; most = std::max(most, megabytes()); }

  public:
    double worst = 0, most = 0;
    Pulse() { m_clock.start(); startTimer(1, Qt::PreciseTimer); }
    void again() { worst = 0; m_last = m_clock.nsecsElapsed(); }
};

class SpeedTest : public QObject {
    Q_OBJECT
    Stage&  s;
    QString at;

    SheetItem* sheet() { // the one of the page that is current
        const double leaf = s.folio() ? s.folio()->leafAt(s.folio()->current()) : 0;
        return static_cast<SheetItem*>(s.seek([&](QQuickItem* i) { auto* p = qobject_cast<SheetItem*>(i); return p && !p->small() && p->leaf() == leaf; }));
    }
    double until(const std::function<bool()>& there, int most = 20000) {
        QElapsedTimer t;
        t.start();
        while (!there() && t.elapsed() < most) QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 5);
        return double(t.nsecsElapsed()) / 1e6;
    }
    bool sharp() { auto* i = sheet(); return i && i->sharp(); }

  public:
    explicit SpeedTest(Stage& stage) : s(stage) {}

  private slots:
    void initTestCase() {
        at = qEnvironmentVariable("PRISM_LARGE");
        if (at.isEmpty()) QSKIP("a folder for large files is missing: PRISM_LARGE");
        if (const auto to = at + "/large.jpg"; !QFile::exists(to)) {
            const auto   part = Plain::scene(1160, 870);
            QImage       all(11600, 8700, QImage::Format_RGB32);
            QPainter     p(&all);
            for (int y = 0; y < 10; ++y) for (int x = 0; x < 10; ++x) p.drawImage(x * 1160, y * 870, part);
            p.end();
            quint32 seed = 1;
            for (int y = 0; y < all.height(); ++y) for (auto *c = reinterpret_cast<QRgb*>(all.scanLine(y)), *end = c + all.width(); c < end; ++c) { seed = seed * 1664525 + 1013904223; const int n = int(seed >> 28) - 8; *c = qRgb(std::clamp(qRed(*c) + n, 0, 255), std::clamp(qGreen(*c) + n, 0, 255), std::clamp(qBlue(*c) + n, 0, 255)); }
            QVERIFY(all.save(to, "jpeg", 90));
            QVERIFY(all.copy(0, 0, 6000, 4000).save(at + "/camera.jpg", "jpeg", 92));
        }
        if (const auto to = at + "/thousand.pdf"; !QFile::exists(to)) {
            Paper p;
            for (int i = 0; i < 1000; ++i) {
                QList<Paper::Line> lines;
                for (int n = 0; n < 46; ++n) lines << Paper::Line{72, 72. + n * 15, "Page " + QByteArray::number(i + 1) + ", line " + QByteArray::number(n + 1) + ": the quick brown fox jumps over the lazy dog, again and again"};
                p.page(lines);
            }
            QFile f(to);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(p.file());
        }
    }
    void cleanup() { s.stop(); Press::the().forget(); s.warnings.clear(); }

    void opens_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("camera.jpg, 24 MP") << "camera.jpg";
        QTest::newRow("large.jpg, 101 MP") << "large.jpg";
        QTest::newRow("thousand.pdf") << "thousand.pdf";
    }
    void opens() {
        QFETCH(QString, name);
        s.start({});
        QTest::qWait(300);
        const double before = megabytes();
        Pulse        pulse;
        QTest::qWait(20);
        pulse.again();
        s.ask("space.open(['" + at + '/' + name + "'])");
        const double shown = until([&] { auto* i = sheet(); return i && i->ready(); }), fine = shown + until([&] { return sharp(); });
        const double gap = pulse.worst;
        QTest::qWait(2500);                                    // what is read ahead
        qInfo("%s: seen after %.0f ms, sharp after %.0f ms; the window waited %.0f ms at the most; %.0f MB before, %.0f MB with it, %.0f MB at the most", qPrintable(name), shown, fine, gap, before, megabytes(), pulse.most);
        QVERIFY(pulse.most < 700);

        // Nearer and further about a place, and from page to page.
        QList<double> took;
        pulse.again();
        for (const double by : {2., 2., 1.5, 0.5, 2., 0.4}) {
            s.ask(QStringLiteral("space.stage.setZoom(space.stage.zoom * %1, 500, 400); space.stage.fit = ''").arg(by));
            took << until([&] { return sharp(); });
        }
        QStringList all;
        for (const double t : took) all << QString::number(t, 'f', 0);
        qInfo("%s: sharp again after a zoom: %s ms; the window waited %.0f ms at the most", qPrintable(name), qPrintable(all.join(", ")), pulse.worst);
        if (s.folio()->kind() != "pdf")
            return;
        pulse.again();
        double worst = 0;
        for (const int page : {500, 501, 999, 20}) { s.ask(QStringLiteral("space.stage.goTo(%1, undefined, true)").arg(page)); worst = std::max(worst, until([&] { return s.folio()->current() == page && sharp(); })); }
        qInfo("%s: a page anywhere is sharp after %.0f ms; the window waited %.0f ms at the most", qPrintable(name), worst, pulse.worst);
        pulse.again();
        s.folio()->finder()->search("line 46: the quick", {});
        const double found = until([&] { return s.folio()->finder()->count() >= 1000; });
        qInfo("%s: %d places found in %.0f ms; the window waited %.0f ms at the most", qPrintable(name), s.folio()->finder()->count(), found, pulse.worst);
        pulse.again();
        s.ask("space.run('rotate:1')");                       // not run(): behind a locked screen that takes a picture, which is slow
        const double turned = until([&] { return sharp(); });
        qInfo("%s: turned and sharp after %.0f ms; the window waited %.0f ms at the most; %.0f MB", qPrintable(name), turned, pulse.worst, megabytes());
    }
    void saves() {                                             // a hundred million pixels with light, from the original at full size
        for (const auto* name : {"camera.jpg", "large.jpg"}) {
            auto f = std::make_unique<Folio>(QList<Loaded>{Folio::load(at + '/' + name, {}, nullptr)}, nullptr);
            f->apply({f->leafAt(0)}, "light", {{"exposure", 0.4}, {"contrast", 0.2}, {"saturation", 0.2}}, "light");
            QSignalSpy    out(f.get(), &Folio::exported);
            Pulse         pulse;
            QElapsedTimer t;
            t.start();
            f->exportTo(QUrl::fromLocalFile(home().path() + "/out.jpg"), {{"format", "jpeg"}, {"quality", 92}});
            QTRY_COMPARE_WITH_TIMEOUT(out.size(), 1, 60000);
            qInfo("%s: lit from the original and written in %lld ms, the window waited %.0f ms at the most, %.0f MB at the most", name, t.elapsed(), pulse.worst, pulse.most);
            QVERIFY(pulse.most < 700);
            f.reset();
            Press::the().forget();
        }
    }
    void slides() {                                            // the sliders of light at the rate of the screen
        if (!Stage::glass()) QSKIP("needs a graphics card");
        s.open({at + "/camera.jpg"});
        s.window()->resize(1440, 860);
        s.window()->setOpacity(0.01);
        s.window()->setPosition(0, 40);
        QTRY_VERIFY(sharp());
        QTest::qWait(1500);
        int  frames = 0;
        auto link = connect(s.window(), &QQuickWindow::frameSwapped, this, [&] { ++frames; }, Qt::DirectConnection);
        const auto id = s.folio()->leafAt(0);
        for (const bool with : {false, true}) {
            s.folio()->preview(id, {{"exposure", 0.1}, {"sharpness", with ? 0.5 : 0.}});
            QTest::qWait(600);
            frames = 0;
            Pulse         pulse;
            QElapsedTimer t;
            t.start();
            for (int i = 0; t.elapsed() < 2000; ++i) { s.folio()->preview(id, {{"exposure", std::sin(i * 0.05)}, {"contrast", 0.3}, {"warmth", 0.2}, {"sharpness", with ? 0.5 : 0.}}); QTest::qWait(8); }
            qInfo("sliders%s: %.0f frames a second, the window waited %.0f ms at the most", with ? " with sharpening" : "", frames * 1000. / double(t.elapsed()), pulse.worst);
        }
        disconnect(link);
        QVERIFY(sheet()->glass());
    }
};
int main(int argc, char** argv) { return onStage<SpeedTest>(argc, argv); }
#include "window_speed_test.moc"
