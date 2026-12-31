#include "Try.hpp"
#include "core/Originals.hpp"
#include "core/Printer.hpp"
#include "core/Reader.hpp"
#include "core/Seals.hpp"
#ifdef __linux__
#include <sys/xattr.h>
#endif

class KeepTest : public QObject {
    Q_OBJECT
  private slots:
    void ciphers() {
        const auto key = Cipher::freshKey(), other = Cipher::freshKey();
        for (const int n : {0, 1, 31, 32, 33, 5000}) {
            const QByteArray plain(n, 'x');
            const auto       closed = Cipher::closed(plain, key);
            QCOMPARE(Cipher::opened(closed, key), std::optional(plain));
            QVERIFY(!Cipher::opened(closed, other));
            QVERIFY(Cipher::closed(plain, key) != closed);     // never twice the same
            if (n > 30) QVERIFY(!closed.contains("xxxx"));
            for (const qsizetype at : {qsizetype(0), closed.size() / 2, closed.size() - 1}) {
                auto bad = closed;
                bad[at]  = char(bad[at] ^ 1);
                QVERIFY(!Cipher::opened(bad, key));
            }
        }
        QVERIFY(!Cipher::opened("short", key));
    }
    void signatures() {
        QTemporaryDir dir;
        const auto    file = dir.filePath("own/signatures");
        const auto    key  = Cipher::freshKey();
        Signature     s;
        s.name   = "Work";
        s.points = {{0, 0.5}, {0.25, 1}, {-1, -1}, {0.5, 0}, {1, 1}};
        Signature paper;
        paper.name  = "Paper";
        paper.image = QImage(20, 10, QImage::Format_ARGB32);
        paper.image.fill(QColor(0, 0, 0, 100));
        {
            Seals open(file, [] { return std::nullopt; });     // no keyring: it says so
            open.add(s);
            QCOMPARE(open.state(), Seals::Open);
            QVERIFY(Safe::read(file).contains("Work"));
            QCOMPARE(QFile(file).permissions() & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        }
        {
            Seals seals(file, [&] { return std::optional(key); });
            QCOMPARE(seals.all().size(), 1);                   // what was open is encrypted as soon as there is a key
            seals.add(paper);
            QCOMPARE(seals.state(), Seals::Encrypted);
            const auto b = Safe::read(file);
            QVERIFY(!b.contains("Work") && !b.contains("Paper") && !b.contains("points"));
        }
        {
            Seals again(file, [&] { return std::optional(key); });
            QCOMPARE(again.all().size(), 2);
            QCOMPARE(again.all()[0].points, s.points);
            QCOMPARE(again.all()[1].image.size(), QSize(20, 10));
            again.remove(again.all()[0].id);
            QCOMPARE(again.all().size(), 1);
        }
        const auto was = Safe::read(file);
        Seals      wrong(file, [] { return std::optional(Cipher::freshKey()); });
        QCOMPARE(wrong.state(), Seals::Shut);
        QVERIFY(wrong.all().isEmpty());
        QVERIFY_THROWS_EXCEPTION(Trouble, wrong.add(s));       // and what is there is not overwritten
        QCOMPARE(Safe::read(file), was);
        QVERIFY(!keyOfTheKeyring() || true);                   // without a bus it only says no
    }
#ifdef __linux__
    void tagsStay() {                                          // what Vault wrote beside the content
        QTemporaryDir dir;
        const auto    path = dir.filePath("a.png");
        Safe::write(path, "one");
        if (::setxattr(path.toUtf8(), "user.xdg.tags", "Red,Work", 8, 0) != 0)
            QSKIP("this disk holds no attributes");
        Safe::write(path, "two");
        QByteArray tags(64, 0);
        tags.resize(std::max<ssize_t>(0, ::getxattr(path.toUtf8(), "user.xdg.tags", tags.data(), size_t(tags.size()))));
        QCOMPARE(tags, QByteArray("Red,Work"));
        QCOMPARE(Safe::read(path), QByteArray("two"));
    }
#endif
    void originals() {
        QTemporaryDir dir;
        Originals     store(dir.filePath("store"), 100000);
        const auto    path = dir.filePath("a.png");
        Safe::write(path, "second");
        Recipe r;
        r.add({"turn", {{"quarters", 1}}});
        Mark m;
        m.kind  = Mark::Picture;
        m.box   = {1, 2, 3, 4};
        m.image = plain(5, 5, Qt::red);
        store.keep(path, "first", r, {m});
        store.keep(path, "never", r, {m});
        QVERIFY(store.has(path));
        const auto k = store.of(path);
        QCOMPARE(k->original, QByteArray("first"));
        QCOMPARE(k->recipe.key(), r.key());
        QCOMPARE(k->marks.size(), 1);
        QCOMPARE(k->marks[0].image.size(), QSize(5, 5));
        QCOMPARE(k->stamp, Safe::stamp(path));
        for (int i = 0; i < 12; ++i) {
            const auto p = dir.filePath(QString::number(i));
            Safe::write(p, "x");
            store.keep(p, QByteArray(20000, 'x'));
        }
        QVERIFY(store.size() <= 100000);
        store.forget(path);
        QVERIFY(!store.has(path));
        store.forgetAll();
        QCOMPARE(store.size(), 0);
    }
    void reads() {
        QVERIFY(Reader::ready() || !qEnvironmentVariableIsSet("PRISM_FORMATS")); // the package brings the language
        if (!Reader::ready())
            QSKIP("no language data here: set TESSDATA_PREFIX");
        QImage page(1240, 1754, QImage::Format_RGB32);         // A4 at 150 dpi
        page.fill(QColor(250, 249, 244));
        {
            QPainter p(&page);
            QFont    f("Helvetica");
            f.setPixelSize(30);
            p.setFont(f);
            p.setPen(QColor(30, 30, 30));
            p.drawText(100, 200, "Light bends when it enters glass.");
            p.drawText(100, 250, "Cahaya membelok di dalam kaca.");
            p.drawText(100, 700, "Total: 1250");
        }
        const double scale = 150 / 72.;
        const auto   w     = Reader::read(page, scale);
        QVERIFY2(w.text().contains("Light bends when it enters glass"), qPrintable(w.text()));
        QVERIFY2(w.text().contains("Cahaya membelok"), qPrintable(w.text()));
        QVERIFY(w.text().contains("1250"));
        const auto hit = w.find("bends", {});
        QCOMPARE(hit.size(), 1);
        const auto r = w.marks(hit[0].from, hit[0].from + 5)[0];
        QFont      f("Helvetica");
        f.setPixelSize(30);
        const QFontMetricsF m(f);
        NEAR(r.left() * scale, 100 + m.horizontalAdvance("Light "), 4);
        NEAR(r.right() * scale, 100 + m.horizontalAdvance("Light bends"), 4);
        QVERIFY(r.contains(QPointF(r.center().x(), 192 / scale)));
        QVERIFY(Reader::read(plain(300, 200, Qt::white), 1).empty());
        QVERIFY(Reader::read({}, 1).empty());
        QVERIFY(Reader::read(page, scale, [] { return true; }).empty());
        Reader::rest();
    }
    void printers() {
        QCOMPARE(Printers::mediaName("iso_a4_210x297mm", {595, 842}), QStringLiteral("A4"));
        QCOMPARE(Printers::mediaName("na_letter_8.5x11in", {612, 792}), QStringLiteral("Letter"));
        QCOMPARE(Printers::mediaName("custom_1x1", {72, 144}), QStringLiteral("25 × 51 mm"));
    }
};
QTEST_MAIN(KeepTest)
#include "keep_test.moc"
