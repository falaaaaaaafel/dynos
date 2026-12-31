// Documents as a window uses them: opened, changed, undone, saved and opened again.
#include "Paper.hpp"
#include "core/Exif.hpp"
#include "model/Bench.hpp"
#include "model/Folio.hpp"
#include "model/Printing.hpp"
#include "model/SheetItem.hpp"

#include <QAbstractItemModelTester>
#include <QClipboard>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSignalSpy>

namespace {
    QVariantList ids(const Folio& f, std::initializer_list<int> which) { QVariantList all; for (const int i : which) all << f.leafAt(i); return all; }
    QString      order(const Folio& f) { QString s; for (int i = 0; i < f.count(); ++i) s += f.state().leaves[i].page < 0 ? "-" : QString::number(f.state().leaves[i].page); return s; }
    struct Nowhere : Printers { QList<PrinterFacts> all() override { return {}; } void facts(PrinterFacts&) override {} int print(const PrintJob&, const QByteArray&) override { return 0; } };
    QImage       scene() {                                     // left red, right blue
        QImage i(80, 40, QImage::Format_RGB32);
        i.fill(QColor("#c02020"));
        QPainter(&i).fillRect(40, 0, 40, 40, QColor("#2020c0"));
        return i;
    }
}

class ModelTest : public QObject {
    Q_OBJECT
    QTemporaryDir                m_dir;
    std::shared_ptr<Originals>   m_old;
    QString put(const QString& name, const QByteArray& b) { const auto p = m_dir.filePath(name); QFile f(p); if (!f.open(QIODevice::WriteOnly)) return {}; f.write(b); return p; }
    std::unique_ptr<Folio> open(const QStringList& paths) {
        QList<Loaded> all;
        for (const auto& p : paths) {
            all << Folio::load(p, {}, m_old.get());
            if (!all.last().trouble.isEmpty()) qWarning() << all.last().trouble;
        }
        return std::make_unique<Folio>(all, m_old);
    }
    static bool done(Folio& f) { return QTest::qWaitFor([&] { return !f.work()->running(); }, 30000); }

  private slots:
    void initTestCase() { m_old = std::make_shared<Originals>(m_dir.filePath("originals")); }

    void opensAndRefuses() {
        const auto f = Folio::load(put("a.pdf", Paper::usual()), {}, nullptr);
        QCOMPARE(f.kind, "pdf");
        QCOMPARE(f.leaves.size(), 3);
        QVERIFY(!Folio::load(put("empty.pdf", ""), {}, nullptr).trouble.isEmpty());
        QVERIFY(!Folio::load(put("noise.png", "noise"), {}, nullptr).trouble.isEmpty());
        QVERIFY(!Folio::load(m_dir.filePath("nowhere"), {}, nullptr).trouble.isEmpty());
        QVERIFY(!Folio::load(m_dir.path(), {}, nullptr).trouble.isEmpty());
        QVERIFY(!Folio::load(put("half.pdf", Paper::usual().left(400)), {}, nullptr).trouble.isEmpty());
        QCOMPARE(Folio::load(put("p.png", encoded(scene(), "PNG")), {}, nullptr).kind, "pictures");
    }
    void movesOnlyWhereItIsSeen() {
        const QByteArray one = QByteArray::fromHex("21f90400030000002c0000000001000100000202440100"); // a dot, for 30 ms
        const auto f = open({put("dots.gif", QByteArray::fromHex("47494638396101000100800000ffffff000000") + one + one + one + ";")});
        QQuickWindow w;
        w.resize(100, 100);
        Reel reel;
        reel.setProperty("folio", QVariant::fromValue(f.get()));
        reel.setParentItem(w.contentItem());
        reel.setSize({50, 50});
        reel.setLeaf(f->leafAt(0));
        QTRY_COMPARE(reel.count(), 3);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QSignalSpy steps(&reel, &Reel::indexChanged);
        reel.setPlaying(true);
        QTRY_VERIFY(steps.size() > 4);
        w.hide();
        QTest::qWait(100);
        steps.clear();
        QTest::qWait(500);
        QCOMPARE(steps.size(), 0);                             // nobody sees it: it waits
        QVERIFY(reel.playing());
        w.show();
        QTRY_VERIFY(steps.size() > 4);
    }
    void theNewestPaperCounts() {                              // the choice is changed while the paper before is still being laid out
        const auto f = open({put("paper.pdf", Paper::usual())});
        Printing   p(std::make_unique<Nowhere>());
        for (const int per : {1, 2, 4, 2, 1, 2})
            p.prepare(f.get(), {{"per", per}, {"leaves", ids(*f, {0, 1, 2})}});
        QTRY_VERIFY_WITH_TIMEOUT(!p.busy(), 30000);
        QVERIFY(p.sheets());
        QCOMPARE(p.sheets()->count(), 2);
    }
    void pagesAndUndo() {
        const auto f = open({put("pages.pdf", Paper::usual())});
        QAbstractItemModelTester watch(f.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(f->title(), "pages.pdf");
        QVERIFY(!f->dirty());
        f->move(ids(*f, {0}), 3);
        QCOMPARE(order(*f), "120");
        QVERIFY(f->dirty());
        QCOMPARE(f->undoName(), "Move Page");
        f->move(ids(*f, {0, 2}), 1);                           // two that do not lie together
        QCOMPARE(order(*f), "102");
        f->insertBlank(1);
        QCOMPARE(order(*f), "1-02");
        f->remove(ids(*f, {0, 1}));
        QCOMPARE(order(*f), "02");
        f->duplicate(ids(*f, {1}));
        QCOMPARE(order(*f), "022");
        f->turn(ids(*f, {0}), -1);
        QCOMPARE(f->state().leaves[0].turn, 3);
        for (int i = 0; i < 6; ++i) f->undo();
        QCOMPARE(order(*f), "012");
        QVERIFY(!f->dirty());                                  // back where it began
        for (int i = 0; i < 6; ++i) f->redo();
        QCOMPARE(order(*f), "022");
        QSignalSpy said(f.get(), &Folio::said);
        f->remove(ids(*f, {0, 1, 2}));
        QCOMPARE(said.size(), 1);                              // not all of them
        QCOMPARE(f->count(), 3);
    }
    void savesAndReadsAgain() {
        const auto path = put("save.pdf", Paper::usual());
        {
            const auto f = open({path});
            Bench      b;
            b.setFolio(f.get());
            const auto leaf = f->leafAt(1);                    // it lies on its side: marks are drawn as it is seen
            const auto s    = f->state().leaves[1].seen();
            QVERIFY(s.width() > s.height());
            b.setTool("rect");
            b.press(leaf, 100, 200, 1, 0, 1);
            b.drag(leaf, 180, 240, 1, 0);
            b.release(leaf, 300, 260, 1, Bench::Command);
            QCOMPARE(f->state().leaves[1].marks.size(), 1);
            const auto seen = f->state().leaves[1].marks[0].mapped(f->state().leaves[1].shown()).box;
            NEAR(seen.x(), 100, 0.01);
            NEAR(seen.width(), 200, 0.01);
            NEAR(seen.height(), 60, 0.01);
            const auto fields = f->fields(f->leafAt(2));
            QCOMPARE(fields.size(), 3);
            QCOMPARE(fields[0].toMap()["label"].toString(), "Your name");
            f->setField(f->leafAt(2), fields[0].toMap()["id"].toInt(), "Emmy");
            QCOMPARE(f->undoName(), "Fill In");
            f->setPrints({{"numbers", true}, {"water", "DRAFT"}});
            f->save();
            QVERIFY(done(*f));
            QVERIFY(!f->dirty());
            QVERIFY(f->hasOriginal());
        }
        const auto f = open({path});
        QCOMPARE(f->count(), 3);
        QCOMPARE(f->state().leaves[1].marks.size(), 1);        // it can still be changed
        QCOMPARE(f->state().leaves[1].marks[0].kind, Mark::Rect);
        QCOMPARE(f->fields(f->leafAt(2))[0].toMap()["value"].toString(), "Emmy");
        QVERIFY(f->textOf(ids(*f, {0})).contains("First page"));
        QVERIFY(!f->dirty());
        f->toOriginal();
        QCOMPARE(f->state().leaves[1].marks.size(), 0);
        QFile raw(path);
        QVERIFY(raw.open(QIODevice::ReadOnly));
        QCOMPARE(raw.readAll(), Paper::usual());
    }
    void redactionIsFinal() {
        const auto path = put("secret.pdf", Paper::usual());
        const auto f    = open({path});
        f->redact("krypton", {});
        QVERIFY(f->hasSeals());
        QCOMPARE(f->state().leaves[0].marks.size(), 1);
        f->save();
        QVERIFY(done(*f));
        QVERIFY(!f->hasSeals());
        QVERIFY(f->undoName().isEmpty());                      // nothing leads back
        QVERIFY(!f->hasOriginal());
        const auto text = f->textOf(ids(*f, {0}));
        QVERIFY(!text.contains("KRYPTON"));
        QVERIFY(text.contains("The secret is"));
        QVERIFY(text.contains("Nothing to hide"));
        QFile raw(path);
        QVERIFY(raw.open(QIODevice::ReadOnly));
        QVERIFY(!raw.readAll().contains("KRYPTON"));
    }
    void pictures() {
        const auto path = put("photo.png", encoded(scene(), "PNG"));
        {
            const auto f = open({path, put("other.png", encoded(plain(10, 10, Qt::green), "PNG"))});
            QCOMPARE(f->count(), 2);
            f->turn(ids(*f, {0}), 1);
            QCOMPARE(f->state().leaves[0].seen(), QSizeF(40, 80));
            f->apply(ids(*f, {0}), "take", {{"corners", QVariantList{0., 0., 1., 0., 1., 0.5, 0., 0.5}}});
            QCOMPARE(f->state().leaves[0].seen(), QSizeF(40, 40));
            NEAR(f->colourAt(f->leafAt(0), 20, 20)["colour"].value<QColor>().red(), 0xc0, 2);
            f->apply(ids(*f, {0, 1}), "scale", {{"part", 0.5}});
            QCOMPARE(f->state().leaves[1].seen(), QSizeF(5, 5));
            QVERIFY(f->dirty());
            f->save();
            QVERIFY(done(*f));
            QVERIFY(!f->dirty());
            QCOMPARE(QImage(path).size(), QSize(20, 20));
        }
        const auto f = open({path});                           // the steps are still there
        QCOMPARE(f->state().leaves[0].recipe.steps.size(), 3);
        QVERIFY(f->hasOriginal());
        f->toOriginal();
        QCOMPARE(f->state().leaves[0].seen(), QSizeF(80, 40));
        f->undo();
        QCOMPARE(f->state().leaves[0].seen(), QSizeF(20, 20));
        f->redo();
        f->save();
        QVERIFY(done(*f));
        QCOMPARE(QImage(path).size(), QSize(80, 40));
        QCOMPARE(QColor(QImage(path).pixel(5, 5)), QColor("#c02020"));
    }
    void exports() {
        const auto f = open({put("out.pdf", Paper::usual())});
        QSignalSpy out(f.get(), &Folio::exported), size(f.get(), &Folio::estimated);
        f->exportTo(QUrl::fromLocalFile(m_dir.filePath("page.png")), {{"format", "png"}, {"dpi", 72}});
        QVERIFY(done(*f));
        QCOMPARE(out.size(), 1);
        const auto files = out[0][0].toStringList();
        QCOMPARE(files.size(), 3);
        QVERIFY(files[0].endsWith("page 1.png"));
        QCOMPARE(QImage(files[1]).size(), QSize(842, 595));
        f->exportTo(QUrl::fromLocalFile(m_dir.filePath("two.pdf")), {{"format", "pdf"}, {"leaves", ids(*f, {0, 2})}});
        QVERIFY(done(*f));
        QCOMPARE(Folio::load(m_dir.filePath("two.pdf"), {}, nullptr).leaves.size(), 2);
        f->estimate({{"format", "jpeg"}, {"quality", 80}});
        f->estimate({{"format", "jpeg"}, {"quality", 20}});    // only the last one is answered
        QTRY_COMPARE(size.size(), 1);
        QVERIFY(size[0][0].toDouble() > 1000);
        // Pictures become a PDF
        const auto p = open({put("one.png", encoded(scene(), "PNG")), put("two.jpg", encoded(scene(), "JPEG", 90))});
        p->exportTo(QUrl::fromLocalFile(m_dir.filePath("album.pdf")), {{"format", "pdf"}});
        QVERIFY(done(*p));
        QCOMPARE(Folio::load(m_dir.filePath("album.pdf"), {}, nullptr).leaves.size(), 2);
    }
    void inserts() {
        const auto f = open({put("host.pdf", Paper::usual())});
        f->insertFiles(1, {QUrl::fromLocalFile(put("in.jpg", encoded(scene(), "JPEG", 90))), QUrl::fromLocalFile(put("in.pdf", Paper::usual()))});
        QVERIFY(done(*f));
        QCOMPARE(f->count(), 7);
        const auto other = open({put("guest.pdf", Paper::usual())});
        f->insertFrom(other.get(), ids(*other, {2}), 0, true);
        QCOMPARE(f->count(), 8);
        QCOMPARE(other->count(), 2);
        f->save();
        QVERIFY(done(*f));
        QCOMPARE(open({m_dir.filePath("host.pdf")})->count(), 8);
    }
    void notesAndFinder() {
        const auto f = open({put("notes.pdf", Paper::usual())});
        QCOMPARE(f->notes().size(), 1);
        const auto n = f->notes()[0].toMap();
        QCOMPARE(n["text"].toString(), "A foreign note");
        const auto id = f->adopt(n["leaf"].toDouble(), n["ref"].toString());
        QVERIFY(id > 0);
        QCOMPARE(f->notes().size(), 1);
        QCOMPARE(f->state().leaves[0].marks.size(), 1);
        f->undo();
        f->removeNote(n["leaf"].toDouble(), n["ref"].toString());
        QCOMPARE(f->notes().size(), 0);
        QCOMPARE(f->outline().size(), 2);
        QCOMPARE(f->outline()[1].toMap()["index"].toInt(), 1);
        f->finder()->search("SIDEWAYS", {});
        QTRY_VERIFY(!f->finder()->running());
        QCOMPARE(f->finder()->count(), 1);
        QCOMPARE(f->finder()->place()["index"].toInt(), 1);
        f->finder()->search("first", {{"case", true}});
        QTRY_VERIFY(!f->finder()->running());
        QCOMPARE(f->finder()->count(), 0);
        // Every page gone that a heading leads to: so is the heading
        f->remove(ids(*f, {1}));
        QCOMPARE(f->outline().size(), 1);
    }
    void tools() {
        const auto f = open({put("tools.pdf", Paper::usual())});
        Bench      b;
        b.setFolio(f.get());
        const auto leaf  = f->leafAt(0);
        const auto marks = [&]() -> const QList<Mark>& { return f->state().leaves[0].marks; };
        const auto draw  = [&](const QString& tool, QPointF a, QPointF c, int holds = Bench::Command) {
            b.setTool(tool);
            b.press(leaf, a.x(), a.y(), 1, holds, 1);
            b.drag(leaf, (a.x() + c.x()) / 2, (a.y() + c.y()) / 2, 1, holds);
            b.release(leaf, c.x(), c.y(), 1, holds);
        };
        draw("arrow", {300, 300}, {400, 300});
        QCOMPARE(marks().last().points.value(1), QPointF(400, 300));
        b.setTool({});
        QCOMPARE(b.press(leaf, 350, 300, 1, 0, 1), "pull");    // in the middle there is the handle that bends it
        b.drag(leaf, 350, 340, 1, 0);
        b.release(leaf, 350, 340, 1, 0);
        NEAR(marks().last().points.value(2).y(), 40, 0.01);
        draw("oval", {100, 400}, {200, 500});
        b.setTool({});
        QCOMPARE(b.press(leaf, 199, 450, 1, 0, 1), "pull");    // its right side
        b.drag(leaf, 230, 450, 1, Bench::Command);
        b.release(leaf, 230, 450, 1, Bench::Command);
        NEAR(marks().last().box.width(), 130, 0.01);
        b.nudge(1, 0);
        b.nudge(1, 0);
        QCOMPARE(f->undoName(), "Move");
        f->undo();
        NEAR(marks().last().box.x(), 100, 0.01);               // both at once
        b.chooseAll(leaf);
        QCOMPARE(b.chosen(), 2);
        b.group(true);
        b.align("left");
        NEAR(marks()[0].bounds().left(), marks()[1].bounds().left(), 0.01);
        b.duplicate();
        QCOMPARE(marks().size(), 4);
        b.remove();
        QCOMPARE(marks().size(), 2);
        b.chooseAll(leaf);
        b.copy();
        b.cut();
        QCOMPARE(marks().size(), 0);
        b.paste(leaf, 100, 100);
        QCOMPARE(marks().size(), 2);
        // Words that are typed
        b.setTool("text");
        b.press(leaf, 100, 600, 1, 0, 1);
        b.release(leaf, 100, 600, 1, 0);
        QVERIFY(!b.editing().isEmpty());
        b.type("Halley");
        b.endTyping();
        QCOMPARE(marks().last().text, "Halley");
        QCOMPARE(f->undoName(), "Text");
        f->undo();
        QCOMPARE(marks().size(), 2);
        // Words of the page
        b.setTool({});
        const auto w = f->words(quint64(leaf));
        const auto r = w->marks(0, 5)[0];
        QCOMPARE(b.over(leaf, r.center().x(), r.center().y(), 1), "text");
        QCOMPARE(b.press(leaf, r.center().x(), r.center().y(), 1, 0, 2), "words");
        b.release(leaf, r.center().x(), r.center().y(), 1, 0);
        QCOMPARE(b.text(), "First");
        b.markText("highlight");
        QCOMPARE(marks().last().kind, Mark::Highlight);
        QVERIFY(!b.hasText());
        b.setTool("underline");                                // and with the tool in the hand
        b.press(leaf, r.left() + 1, r.center().y(), 1, 0, 1);
        b.drag(leaf, r.right() + 40, r.center().y(), 1, 0);
        b.release(leaf, r.right() + 40, r.center().y(), 1, 0);
        QCOMPARE(marks().last().kind, Mark::Underline);
        // A length, and how long it really is
        draw("length", {100, 700}, {172, 700});
        QCOMPARE(marks().last().text, "25.4 mm");
        b.calibrate(5, "m");
        QCOMPARE(marks().last().text, "5 m");
        b.setTool("angle");
        b.press(leaf, 300, 700, 1, 0, 1);
        b.drag(leaf, 400, 700, 1, 0);
        b.release(leaf, 400, 700, 1, 0);
        b.follow(leaf, 300, 600, 1);
        b.press(leaf, 300, 600, 1, 0, 1);
        QCOMPARE(marks().last().text, QStringLiteral("90°"));
        // A sketch becomes what it was meant to be
        b.setTool("sketch");
        b.press(leaf, 400, 500, 1, 0, 1);
        for (int i = 1; i <= 40; ++i) b.drag(leaf, 400 + 50 * std::sin(i * M_PI / 20), 550 - 50 * std::cos(i * M_PI / 20), 1, 0);
        b.release(leaf, 400, 500, 1, 0);
        QCOMPARE(marks().last().kind, Mark::Oval);
        // Escape: from the hand to the tool
        b.setTool("rect");
        b.press(leaf, 10, 10, 1, 0, 1);
        b.drag(leaf, 60, 60, 1, 0);
        const auto before = marks().size();
        b.cancel();
        QCOMPARE(marks().size(), before);
        QCOMPARE(b.tool(), "rect");
        b.cancel();
        QCOMPARE(b.tool(), "");
    }
    void formsWithoutFields() {                                // a printed line and a printed box
        Paper p;
        p.page({{72, 80, "Name"}}, {}, 595, 842, "0 0 0 RG 1 w 120 700 m 320 700 l S 100 600 12 12 re S\n");
        const auto f = open({put("printed.pdf", p.file())});
        Bench      b;
        b.setFolio(f.get());
        b.setTool("tick");
        b.press(f->leafAt(0), 107, 842 - 605, 1, 0, 1);
        const auto box = f->state().leaves[0].marks.value(0).box;
        NEAR(box.center().x(), 106, 0.8);
        NEAR(box.center().y(), 842 - 606, 0.8);
        QVERIFY(box.width() < 12.5);
        b.setTool("text");
        b.press(f->leafAt(0), 125, 842 - 706, 1, 0, 1);
        b.release(f->leafAt(0), 125, 842 - 706, 1, 0);
        b.type("Ada");
        b.endTyping();
        const auto t = f->state().leaves[0].marks.value(1);
        QCOMPARE(t.text, "Ada");
        QVERIFY(t.box.bottom() > 842 - 706 && t.box.bottom() < 842 - 690);
        QVERIFY(t.box.width() > 150);                          // as long as the line
    }
    void readsText() {
        QImage i(900, 200, QImage::Format_RGB32);
        i.fill(Qt::white);
        QPainter q(&i);
        q.setFont(QFont("Helvetica", 48));
        q.drawText(40, 120, "Refraction bends light");
        q.end();
        i.setDotsPerMeterX(11811);
        i.setDotsPerMeterY(11811);
        const auto f = open({put("scan.png", encoded(i, "PNG"))});
        QVERIFY(f->canRead(f->leafAt(0)));
        f->read(ids(*f, {0}), false);
        QVERIFY(QTest::qWaitFor([&] { return !f->reader()->running(); }, 60000));
        QCOMPARE(f->textOf(ids(*f, {0})).trimmed(), "Refraction bends light");
        QVERIFY(!f->dirty());
        QVERIFY(!f->canRead(f->leafAt(0)));
        f->finder()->search("bends", {});
        QTRY_COMPARE(f->finder()->count(), 1);
    }
    void otherPrograms() {
        const auto path = put("watched.pdf", Paper::usual());
        const auto f    = open({path});
        QCOMPARE(f->look(), "");
        Paper p;
        p.page({{72, 80, "Another"}});
        QTest::qWait(20);
        put("watched.pdf", p.file());
        QCOMPARE(f->look(), "changed");
        f->reload();
        QCOMPARE(f->count(), 1);
        QCOMPARE(f->look(), "");
        QFile::remove(path);
        QCOMPARE(f->look(), "gone");
    }
    void tellsAll() {
        const auto f = open({put("tell.pdf", Paper::usual())});
        QSignalSpy spy(f.get(), &Folio::inspected);
        f->inspect(f->leafAt(0));
        QTRY_COMPARE(spy.size(), 1);
        QStringList names;
        for (const auto& v : spy[0][1].toMap()["facts"].toList()) names << v.toMap()["group"].toString() + '/' + v.toMap()["name"].toString();
        for (const auto* n : {"File/Size", "Document/Author", "Document/Page Size", "Permissions/Printing", "Fonts/Helvetica"}) QVERIFY2(names.contains(n), n);
    }
    void ofAnotherProgram() {                                  // the file was replaced after Prism had changed it: the two are not mixed up
        const auto path = put("shot.png", encoded(plain(40, 20, Qt::red), "PNG"));
        {
            const auto f = open({path});
            f->turn(ids(*f, {0}), 1);
            f->save();
            QVERIFY(done(*f));
        }
        QFile::remove(path);
        put("shot.png", encoded(plain(60, 30, Qt::blue), "PNG"));
        {
            const auto f = open({path});
            QCOMPARE(f->state().leaves[0].seen(), QSizeF(60, 30));
            f->turn(ids(*f, {0}), 1);
            f->save();
            QVERIFY(done(*f));
        }
        const auto f = open({path});
        QCOMPARE(f->state().leaves[0].seen(), QSizeF(30, 60));
        QCOMPARE(f->colourAt(f->leafAt(0), 5, 5)["colour"].value<QColor>(), QColor(Qt::blue));
        // A document in the same way
        const auto paper = put("bill.pdf", Paper::usual());
        Paper      p;
        p.page({{72, 80, "Another"}});
        for (const auto& b : {Paper::usual(), p.file()}) {
            QFile::remove(paper);
            put("bill.pdf", b);
            const auto d = open({paper});
            d->turn(ids(*d, {0}), 1);
            d->save();
            QVERIFY(done(*d));
        }
        const auto d = open({paper});
        d->toOriginal();
        QFile raw(paper);
        QVERIFY(raw.open(QIODevice::ReadOnly));
        QCOMPARE(raw.readAll(), p.file());
    }
    void originalWithPassword() {                              // the password was taken off since
        const auto path = put("lock.pdf", Paper::usual());
        {
            const auto f = open({path});
            f->setLock({{"open", "word"}});
            f->save();
            QVERIFY(done(*f));
        }
        m_old->forget(path);
        {
            Folio f({Folio::load(path, "word", m_old.get())}, m_old);
            QCOMPARE(f.count(), 3);
            f.setLock({});
            f.save();
            QVERIFY(done(f));
        }
        const auto  f = open({path});
        QSignalSpy  said(f.get(), &Folio::said);
        const auto  was = Safe::read(path);
        QVERIFY(f->hasOriginal());
        f->toOriginal();
        QCOMPARE(said.size(), 1);
        QCOMPARE(f->count(), 3);
        QCOMPARE(Safe::read(path), was);
    }
    void nothingLeft() {                                       // every picture was taken out
        const auto f = open({put("only.png", encoded(scene(), "PNG"))});
        f->remove(ids(*f, {0}));
        QCOMPARE(f->count(), 0);
        QSignalSpy out(f.get(), &Folio::exported), saved(f.get(), &Folio::saved);
        f->saveAs(QUrl::fromLocalFile(m_dir.filePath("none.png")));
        QVERIFY(done(*f));
        f->exportTo(QUrl::fromLocalFile(m_dir.filePath("none.jpg")), {{"format", "jpeg"}});
        QVERIFY(done(*f));
        f->estimate({{"format", "jpeg"}});
        QTest::qWait(200);
        QCOMPARE(out.size() + saved.size(), 0);
        QVERIFY(!QFile::exists(m_dir.filePath("none.png")));
    }
    void cutsTheRightOne() {                                   // while one is cut out another is taken away
        const auto   f    = open({put("one.png", encoded(plain(50, 50, Qt::red), "PNG")), put("two.png", encoded(plain(80, 80, Qt::blue), "PNG"))});
        const auto   two  = ids(*f, {1});
        QVariantMap  part{{"kind", "lasso"}, {"points", QVariantList{0.25, 0.25, 0.75, 0.25, 0.75, 0.75, 0.25, 0.75}}};
        f->apply(two, "cut", part);
        f->remove(ids(*f, {0}));
        QVERIFY(done(*f));
        QTRY_COMPARE(f->state().leaves[0].recipe.steps.size(), 1);
        QCOMPARE(f->count(), 1);
        QCOMPARE(f->state().leaves[0].size, QSizeF(40, 40));
    }
    void whatIsGoneIsAskedForOnce() {                          // a file that went away is not drawn again and again
        const auto path = put("away.png", encoded(scene(), "PNG"));
        const auto f    = open({path});
        QFile::remove(path);
        QQuickWindow w;
        w.resize(200, 200);
        w.show();
        SheetItem  s(w.contentItem());
        QSignalSpy drawn(&s, &SheetItem::readyChanged);
        s.setSize({160, 80});
        s.setFolio(f.get());
        s.setLeaf(f->leafAt(0));
        QTRY_VERIFY(!s.trouble().isEmpty());
        drawn.clear();
        QTest::qWait(500);
        QVERIFY2(drawn.size() <= 1, qPrintable(QString::number(drawn.size())));
    }
    void neverHalfWritten() {
        const auto path = put("locked/x.pdf", {});             // the folder does not exist
        Q_UNUSED(path)
        const auto f = open({put("w.pdf", Paper::usual())});
        QSignalSpy said(f.get(), &Folio::said);
        f->saveAs(QUrl::fromLocalFile(m_dir.filePath("nowhere/at/all.pdf")));
        QVERIFY(done(*f));
        QCOMPARE(said.size(), 1);
        QVERIFY(QFile::exists(m_dir.filePath("w.pdf")));
    }
};
QTEST_MAIN(ModelTest)
#include "model_test.moc"
