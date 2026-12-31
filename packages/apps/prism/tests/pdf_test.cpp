#include "Paper.hpp"
#include "core/Binder.hpp"
#include "core/Pdf.hpp"
#include "core/Picture.hpp"

#include <QRandomGenerator>
#include <atomic>
#include <thread>

namespace {
    PdfPtr open(const QByteArray& b, const QByteArray& password = {}) { return Pdf::open(b, password, nullptr); }
    QString text(const QByteArray& b, int page, const QByteArray& password = {}) { const auto p = open(b, password); return p ? p->words(page)->text() : QStringLiteral("broken"); }
    Binder::Order all(const QByteArray& b, const QByteArray& password = {}) {
        Binder::Order o;
        o.sources = {{b, password}};
        const auto p = open(b, password);
        for (int i = 0; i < p->pages(); ++i) {
            Binder::Sheet s;
            s.source = 0;
            s.page   = i;
            s.size   = p->size(i);
            o.sheets << s;
        }
        return o;
    }
    double dark(const QImage& i, const QRectF& r, double scale) { // how much ink is in there, 0..1
        double sum = 0;
        int    n   = 0;
        for (int y = int(r.top() * scale); y < int(r.bottom() * scale); ++y)
            for (int x = int(r.left() * scale); x < int(r.right() * scale); ++x, ++n)
                sum += 1 - qGray(i.pixel(std::clamp(x, 0, i.width() - 1), std::clamp(y, 0, i.height() - 1))) / 255.;
        return n ? sum / n : 0;
    }
    Mark mark(Mark::Kind k, QRectF box) {
        Mark m;
        m.id   = 1;
        m.kind = k;
        m.box  = box;
        m.when = QDateTime::currentDateTime();
        return m;
    }
}

class PdfTest : public QObject {
    Q_OBJECT
    QByteArray usual = Paper::usual();
  private slots:
    void looks() {
        const auto p = open(usual);
        QVERIFY(p);
        QCOMPARE(p->pages(), 3);
        QCOMPARE(p->size(0), QSizeF(595, 842));
        QCOMPARE(p->size(1), QSizeF(842, 595));                // on its side
        QCOMPARE(p->facts().title, QStringLiteral("Paper"));
        QVERIFY(p->facts().form && !p->facts().encrypted);
        QVERIFY(p->words(0)->text().startsWith("First page of the paper"));
        const auto links = p->links(0);
        QCOMPARE(links.size(), 2);                             // the one that wants to start a program is not among them
        QCOMPARE(links[0].url, QStringLiteral("https://example.org/a"));
        QCOMPARE(links[1].page, 1);
        NEAR(links[0].area.top(), 842 - 780, 0.5);
        const auto outline = p->outline();
        QCOMPARE(outline.size(), 2);
        QCOMPARE(outline[1].page, 1);
        NEAR(outline[0].y, 142, 1);
        // The box of a word is where its ink is.
        const auto image = p->render(0, 2);
        QCOMPARE(image.size(), QSize(1190, 1684));
        const auto w = p->words(0)->words()[0];
        QVERIFY(dark(image, w.box, 2) > 0.1);
        if (const auto to = qEnvironmentVariable("PICTURES"); !to.isEmpty()) image.save(to + "/pdf-usual.png");
        QVERIFY(dark(image, w.box.translated(0, 60), 2) < 0.01);
        QCOMPARE(p->render(0, 2, QRectF(50, 60, 100, 40)).convertToFormat(QImage::Format_RGB32), image.copy(100, 120, 200, 80));
        QVERIFY(p->render(0, 1, {}, {}, [] { return true; }).isNull());
        QVERIFY(!p->fonts().isEmpty());
        QVERIFY(p->render(9, 1).isNull());
    }
    void hiddenNotes() {
        const auto p     = open(usual);
        const auto notes = Binder::notes(usual, {});
        QCOMPARE(notes.size(), 1);
        QCOMPARE(notes[0].kind, QStringLiteral("Highlight"));
        QCOMPARE(notes[0].text, QStringLiteral("A foreign note"));
        QCOMPARE(notes[0].author, QStringLiteral("Galileo"));
        QCOMPARE(notes[0].mark->kind, Mark::Highlight);
        QVERIFY(!notes[0].ours);
        const auto at    = notes[0].box;
        const QPoint spot(100, int(at.top()) + 2);             // above the letters
        const auto with = p->render(0, 1), without = p->render(0, 1, {}, {at}), again = p->render(0, 1);
        QVERIFY(qBlue(with.pixel(spot)) < 120);
        QCOMPARE(without.pixel(spot), qRgb(255, 255, 255));
        QCOMPARE(again, with);
    }
    void fills() {
        const auto p = open(usual);
        auto       f = p->fields(2);
        QCOMPARE(f.size(), 3);
        QCOMPARE(f[0].name, QStringLiteral("name"));
        QCOMPARE(f[0].label, QStringLiteral("Your name"));
        QCOMPARE(f[2].choices, (QStringList{"Mars", "Venus", "Earth"}));
        QVERIFY(p->values().isEmpty());
        QCOMPARE(p->filled(), usual);
        const auto before = p->render(2, 1);
        QVERIFY(p->set(2, f[0].id, "Johannes"));
        QVERIFY(p->set(2, f[1].id, true));
        QVERIFY(p->set(2, f[2].id, QVariantList{1}));
        QVERIFY(!p->set(2, f[1].id, true));
        const auto state = p->values();
        QCOMPARE(state.size(), 3);
        QVERIFY(p->render(2, 1) != before);
        const auto file = Binder::write(all(p->filled()));
        const auto q    = open(file);
        f = q->fields(2);
        QCOMPARE(f[0].value.toString(), QStringLiteral("Johannes"));
        QCOMPARE(f[1].value.toBool(), true);
        QCOMPARE(f[2].value.toList(), QVariantList{1});
        p->restore({});                                        // undo
        QVERIFY(p->values().isEmpty());
        QCOMPARE(p->fields(2)[0].value.toString(), QString());
        p->restore(state);
        QCOMPARE(p->fields(2)[0].value.toString(), QStringLiteral("Johannes"));
    }
    void pages() {
        auto o = all(usual);
        std::swap(o.sheets[0], o.sheets[1]);
        o.sheets.removeLast();
        o.sheets[1].turn = 1;
        Binder::Sheet blank;
        blank.size = {300, 200};
        o.sheets << blank << o.sheets[0];
        const auto b = Binder::write(o);
        const auto p = open(b);
        QVERIFY(p);
        QCOMPARE(p->pages(), 4);
        QVERIFY(p->words(0)->text().contains("Sideways"));
        QVERIFY(p->words(3)->text().contains("Sideways"));
        QCOMPARE(p->size(1), QSizeF(842, 595));
        QCOMPARE(p->size(2), QSizeF(300, 200));
        QVERIFY(p->words(2)->empty());
        QCOMPARE(p->outline().size(), 2);
        QCOMPARE(p->outline()[1].page, 0);                     // it still leads to the same page, which is the first one now
        QVERIFY(!Binder::holds(b, {}, "A form"));              // the page that went is not in the file, nor its fields
        QVERIFY(!Binder::holds(b, {}, "planet"));
        QVERIFY(Binder::holds(b, {}, "KRYPTON"));
        // Without the page that an entry of the contents leads to, the entry goes.
        auto less = all(usual);
        less.sheets.removeAt(1);
        const auto l = open(Binder::write(less));
        QCOMPARE(l->pages(), 2);
        QCOMPARE(l->outline().size(), 1);
        QCOMPARE(l->fields(1).size(), 3);                      // and the form still works
    }
    void merges() {
        auto o = all(usual);
        o.sources << Binder::Source{usual, {}};
        auto s   = o.sheets[2];
        s.source = 1;
        o.sheets << s << s;
        const auto p = open(Binder::write(o));
        QCOMPARE(p->pages(), 5);
        QCOMPARE(p->fields(3).size(), 3);
        QVERIFY(p->set(3, p->fields(3)[0].id, "One"));         // fields of the same name in another file are fields of their own
        QCOMPARE(p->fields(2)[0].value.toString(), QString());
        QCOMPARE(p->fields(4).size(), 3);
    }
    void marks_data() {
        QTest::addColumn<int>("page");
        QTest::addColumn<int>("turn");
        QTest::addColumn<QRectF>("crop");
        QTest::newRow("upright") << 0 << 0 << QRectF();
        QTest::newRow("on its side") << 1 << 0 << QRectF();
        QTest::newRow("turned") << 0 << 1 << QRectF();
        QTest::newRow("turned thrice, on its side") << 1 << 3 << QRectF();
        QTest::newRow("cropped") << 0 << 0 << QRectF(50, 60, 400, 500);
        QTest::newRow("cropped and turned") << 1 << 1 << QRectF(50, 60, 400, 500);
    }
    void marks() {
        QFETCH(int, page);
        QFETCH(int, turn);
        QFETCH(QRectF, crop);
        auto  o = all(usual);
        auto& s = o.sheets[page];
        s.turn  = turn;
        s.crop  = crop;
        auto box = mark(Mark::Rect, {200, 300, 80, 40});
        box.fill = Qt::red;
        auto words = mark(Mark::Text, {200, 400, 120, 24});
        words.text = QStringLiteral("Grüße & λ");
        words.id   = 2;
        auto line  = mark(Mark::Arrow, {});
        line.points = {{100, 250}, {180, 280}};
        line.id     = 3;
        auto high  = mark(Mark::Highlight, {});
        high.rects = {{100, 350, 60, 12}};
        high.line  = QColor(255, 230, 0);
        high.id    = 4;
        auto pic   = mark(Mark::Picture, {300, 450, 40, 40});
        pic.image  = plain(20, 20, Qt::blue);
        pic.turn   = 30;
        pic.id     = 5;
        s.marks = {box, words, line, high, pic};
        const auto b = Binder::write(o);
        const auto p = open(b);
        QVERIFY(p);
        const QRectF c = crop.isEmpty() ? QRectF(QPointF(), s.size) : crop;
        QCOMPARE(p->size(page), turn % 2 ? c.size().transposed() : c.size());
        // Seen by poppler, which knows nothing of us, each is where it was put.
        const auto place = [&](QPointF q) {
            q -= c.topLeft();
            for (int i = 0; i < turn; ++i) q = QPointF((i % 2 ? c.width() : c.height()) - q.y(), q.x());
            return q;
        };
        const auto image = p->render(page, 2);
        const auto at    = [&](double x, double y) { return QColor(image.pixel((place({x, y}) * 2).toPoint())); };
        QVERIFY2(at(240, 320).red() > 240 && at(240, 320).green() < 20, qPrintable(at(240, 320).name()));
        QCOMPARE(at(190, 320), QColor(Qt::white));
        QVERIFY(at(130, 356).blue() < 60 && at(130, 356).red() > 240);
        QVERIFY(at(320, 470).blue() > 240 && at(320, 470).red() < 20);
        QVERIFY(at(140, 265).green() < 200);
        // And Prism finds its marks again, in the space of the page as it is seen now.
        const auto notes = Binder::notes(b, {});
        int found = 0;
        for (const auto& n : notes)
            if (n.page == page && n.ours) {
                ++found;
                const auto was = s.marks[found - 1];
                QCOMPARE(n.mark->kind, was.kind);
                const auto m = place(was.middle()), is = n.mark->middle();
                NEAR(is.x(), m.x(), 0.01);
                NEAR(is.y(), m.y(), 0.01);
                if (was.kind == Mark::Text) QCOMPARE(n.mark->text, was.text);
                if (was.kind == Mark::Picture) QCOMPARE(n.mark->image.size(), QSize(20, 20));
            }
        QCOMPARE(found, 5);
        // Taken away again: nothing is left of them, the foreign note stays.
        auto again = all(b);
        for (const auto& n : notes)
            if (n.ours)
                again.sheets[n.page].gone << n.ref;
        const auto clean = Binder::write(again);
        QCOMPARE(Binder::notes(clean, {}).size(), 1);
        QVERIFY(!Binder::holds(clean, {}, "PrismMark"));
    }
    void burnt() {
        auto o    = all(usual);
        auto text = mark(Mark::Text, {100, 500, 300, 40});
        text.text = "COPY";
        text.size = 30;
        o.sheets[0].burnt = {text};
        o.sheets[1].burnt = {text};
        const auto b = Binder::write(o);
        const auto p = open(b);
        QVERIFY(p->words(0)->text().contains("COPY"));
        QVERIFY(p->words(0)->text().contains("First page"));
        const auto w = p->words(1)->find("COPY", {});
        QCOMPARE(w.size(), 1);
        NEAR(p->words(1)->marks(w[0].from, w[0].from + 4)[0].top(), 500, 14);
        QCOMPARE(Binder::notes(b, {}).size(), 1);
    }
    void redacts() {                                           // the proof: what was hidden is in no byte of the new file
        const auto source = open(usual);
        QVERIFY(Binder::holds(usual, {}, "KRYPTON"));
        auto  o = all(usual);
        auto& s = o.sheets[0];
        const auto hit = source->words(0)->find("KRYPTON", {})[0];
        s.sealed = true;
        s.seals  = source->words(0)->marks(hit.from, hit.from + hit.count);
        s.image  = source->render(0, 300 / 72.);
        {
            QPainter p(&s.image);
            for (const auto& r : s.seals) p.fillRect(QRectF(r.topLeft() * 300 / 72, r.size() * 300 / 72), Qt::black);
        }
        s.words = std::make_shared<const Words>(source->words(0)->without(s.seals));
        const auto b = Binder::write(o);
        QVERIFY(!Binder::holds(b, {}, "KRYPTON"));
        for (int i = 0; i < 3; ++i)
            QVERIFY(!text(b, i).contains("KRYPTON"));
        const auto p = open(b);
        QVERIFY2(p->words(0)->text().contains("The secret is"), qPrintable(p->words(0)->text())); // the rest can still be searched and copied
        QVERIFY(p->words(0)->text().contains("here"));
        const auto image = p->render(0, 2);
        QVERIFY2(dark(image, s.seals[0].adjusted(1, 1, -1, -1), 2) > 0.98, qPrintable(QString::number(dark(image, s.seals[0].adjusted(1, 1, -1, -1), 2))));
        // The unseen words lie on the seen ones.
        const auto was = source->words(0)->words()[0].box, is = p->words(0)->words()[0].box;
        NEAR(is.left(), was.left(), 1);
        NEAR(is.right(), was.right(), 1.5);
        NEAR(is.center().y(), was.center().y(), 2);
        QVERIFY(dark(image, was, 2) > 0.1);
        QCOMPARE(p->links(0).size(), 2);
        // Redaction of a form page takes the fields and what is in them.
        QVERIFY(source->set(2, source->fields(2)[0].id, "XENON"));
        auto f = all(source->filled());
        QVERIFY(Binder::holds(f.sources[0].bytes, {}, "XENON"));
        f.sheets[2].sealed = true;
        f.sheets[2].seals  = {source->fields(2)[0].box};
        f.sheets[2].image  = plain(100, 141, Qt::white);
        const auto none    = Binder::write(f);
        QVERIFY(!Binder::holds(none, {}, "XENON"));
        QVERIFY(open(none)->fields(2).isEmpty());
        source->restore({});
    }
    void typesWhileOthersRead() {                              // a search and the pages that are drawn ahead ask for words while a form is filled in
        const auto        p  = open(Paper::usual());
        const int         id = p->fields(2)[0].id;
        std::atomic<bool> stop = false;
        std::vector<std::thread> others;
        for (int n = 0; n < 3; ++n) others.emplace_back([&] { while (!stop) for (int i = 0; i < 3; ++i) { p->text(i); p->ahead(i); } });
        for (int k = 0; k < 3000; ++k) p->set(2, id, QString::number(k));
        stop = true;
        for (auto& t : others) t.join();
        QCOMPARE(p->fields(2)[0].value.toString(), "2999");
        QVERIFY(!p->text(2).isEmpty());
    }
    void locks() {
        auto o         = all(usual);
        o.locking      = Binder::Order::Set;
        o.lock         = {true, "open", "own", true, false, false};
        const auto b   = Binder::write(o);
        Pdf::Answer a;
        QVERIFY(!Pdf::open(b, {}, &a));
        QCOMPARE(a, Pdf::NeedsPassword);
        QVERIFY(!Pdf::open(b, "wrong", &a));
        QCOMPARE(a, Pdf::WrongPassword);
        const auto p = Pdf::open(b, "open", &a);
        QCOMPARE(a, Pdf::Fine);
        QVERIFY(p->facts().encrypted && p->facts().print && !p->facts().copy && !p->facts().change);
        QVERIFY(!b.contains("KRYPTON"));
        const auto kept = Binder::write(all(b, "own"));        // saved once more it is still locked
        QVERIFY(!Pdf::open(kept, {}, &a));
        QCOMPARE(a, Pdf::NeedsPassword);
        auto free    = all(b, "own");
        free.locking = Binder::Order::Remove;
        QVERIFY(Pdf::open(Binder::write(free), {}, &a));
        QVERIFY(Binder::notes(b, "own").size() == 1);
        QVERIFY_THROWS_EXCEPTION(Trouble, Binder::write([&] { auto w = all(b, "open"); w.sources[0].password = "no"; return w; }()));
    }
    void pictures() {
        Binder::Order o;
        QImage photo(400, 300, QImage::Format_RGB32);
        for (int y = 0; y < 300; ++y)
            for (int x = 0; x < 400; ++x) photo.setPixel(x, y, qRgb(x * 255 / 400, y * 255 / 300, (x * y) % 255));
        Binder::Sheet s;
        s.size  = {400, 300};
        s.image = photo;
        s.jpeg  = encoded(photo, "jpeg", 80);
        o.sheets << s;
        s.jpeg.clear();
        s.image = plain(100, 100, Qt::red);
        s.size  = {200, 200};
        o.sheets << s;
        QImage clear(50, 50, QImage::Format_ARGB32);
        clear.fill(QColor(0, 0, 255, 128));
        s.image = clear;
        o.sheets << s;
        o.tells = true;
        o.title = QStringLiteral("Ünïcode");
        const auto b = Binder::write(o);
        QVERIFY(b.contains(encoded(photo, "jpeg", 80)));       // not coded twice
        const auto p = open(b);
        QCOMPARE(p->pages(), 3);
        QCOMPARE(p->facts().title, QStringLiteral("Ünïcode"));
        QVERIFY(QColor(p->render(1, 1).pixel(100, 100)).red() > 250);
        const QColor half(p->render(2, 1).pixel(100, 100));
        NEAR(half.red(), 127, 3);
        QVERIFY(half.blue() > 250);
    }
    void squeezes() {
        Binder::Order o;
        QImage photo(1600, 1200, QImage::Format_RGB32);
        for (int y = 0; y < 1200; ++y)
            for (int x = 0; x < 1600; ++x) photo.setPixel(x, y, qRgb(int(127 + 120 * std::sin(x / 90.)), int(127 + 120 * std::sin(y / 70.)), (x ^ y) & 63));
        Binder::Sheet s;
        s.size  = {400, 300};
        s.jpeg  = encoded(photo, "jpeg", 95);
        s.image = photo;
        o.sheets << s;
        const auto big  = Binder::write(o);
        auto       q    = all(big);
        q.squeeze       = true;
        q.dpi           = 100;
        q.quality       = 60;
        const auto small = Binder::write(q);
        QVERIFY2(small.size() < big.size() / 5, qPrintable(QString::number(small.size())));
        const auto a = open(big)->render(0, 1), c = open(small)->render(0, 1);
        NEAR(qRed(a.pixel(200, 150)), qRed(c.pixel(200, 150)), 14);
        // One with only words gets no larger.
        auto w = all(usual);
        w.squeeze = true;
        QVERIFY(Binder::write(w).size() < usual.size());
    }
    void forgets() {
        auto o    = all(usual);
        o.forgets = true;
        QVERIFY(Binder::holds(usual, {}, "Kepler"));
        QVERIFY(!Binder::holds(Binder::write(o), {}, "Kepler"));
    }
    void imposes() {
        const auto b = Binder::impose(usual, {}, {842, 595}, {{{0, {0, 0, 421, 595}}, {1, {421, 0, 421, 595}}}, {{2, {0, 0, 842, 595}}}}, true);
        const auto p = open(b);
        QCOMPARE(p->pages(), 2);
        QCOMPARE(p->size(0), QSizeF(842, 595));
        const auto all = p->words(0)->text();
        QVERIFY(all.contains("First page") && all.contains("Sideways"));
        const auto w = p->words(0)->find("Sideways", {})[0];
        const auto r = p->words(0)->marks(w.from, w.from + 8)[0];
        // Page two is 842 x 595 as it is seen, half as large in its cell and in the middle of it.
        const auto was = open(usual)->words(1)->marks(0, 8)[0];
        NEAR(r.left(), 421 + was.left() / 2, 2);
        NEAR(r.top(), (595 - 297.5) / 2 + was.top() / 2, 2);
    }
    void broken() {
        QRandomGenerator r(3);
        Pdf::Answer      a;
        QVERIFY(!Pdf::open({}, {}, &a));
        QVERIFY(!Pdf::open("%PDF-1.4 and nothing else", {}, &a));
        QCOMPARE(a, Pdf::Broken);
        int opened = 0;
        for (int round = 0; round < 150; ++round) {
            auto b = usual.left(round % 4 ? usual.size() : r.bounded(int(usual.size())));
            for (int k = 0; k < 12 && !b.isEmpty(); ++k)
                b[r.bounded(int(b.size()))] = char(r.bounded(256));
            if (const auto p = Pdf::open(b, {}, &a)) {
                ++opened;
                for (int i = 0; i < std::min(3, p->pages()); ++i) {
                    p->render(i, 0.3);
                    p->words(i);
                    p->links(i);
                    p->fields(i);
                }
                p->outline();
                p->fonts();
                try { Binder::write(all(b)); } catch (const Trouble&) {}
            }
            Binder::notes(b, {});
        }
        QVERIFY(opened > 20);
        QVERIFY_THROWS_EXCEPTION(Trouble, Binder::write(all(usual), "/nowhere/x.pdf"));
        try {
            Binder::write(all(usual), {}, [] { return true; });
            QFAIL("it did not stop");
        } catch (const Trouble& t) {
            QVERIFY(t.text.isEmpty());
        }
    }
};
QTEST_MAIN(PdfTest)
#include "pdf_test.moc"
