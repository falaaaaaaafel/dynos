// Names, archives and conversions. Where a program is missing, a small script takes its place: it writes down what it
// was told and makes the file it should. So this proves what we ask for, not what ffmpeg does with it.
#include "../core/Archive.hpp"
#include "../core/Convert.hpp"
#include "../core/Names.hpp"
#include "Ground.hpp"

#include <QElapsedTimer>
#include <QMimeDatabase>

class ToolsTest : public QObject {
    Q_OBJECT

    static QStringList sorted(QStringList names) {
        std::sort(names.begin(), names.end(), [](const auto& a, const auto& b) { return Names::sortKey(a) < Names::sortKey(b); });
        return names;
    }
    static Convert::Task task(const QString& from, const QString& to) {
        Convert::Task t;
        t.from = from;
        t.to = to;
        t.in = "/n/in." + from;
        t.work = "/w";
        t.title = "-A title; rm -rf $HOME";
        t.folder = "/f";
        return t;
    }

  private slots:
    void order() {
        QCOMPARE(sorted({"file10", "file2", "File1", "file02b", "file"}), (QStringList{"file", "File1", "file2", "file02b", "file10"}));
        QCOMPARE(sorted({"z", "é", "e", "f", "É2"}), (QStringList{"e", "é", "É2", "f", "z"}));
        QCOMPARE(sorted({"v1.10.0", "v1.9.12", "v1.9.2"}), (QStringList{"v1.9.2", "v1.9.12", "v1.10.0"}));
        QCOMPARE(sorted({"a123456789012345678901", "a99999999999999999999"}), (QStringList{"a99999999999999999999", "a123456789012345678901"}));
        QCOMPARE(sorted({"b", "007", "8", "a"}), (QStringList{"007", "8", "a", "b"}));
    }
    void endings() {
        const auto end = [](const QString& n) { return n.mid(Names::ending(n)); };
        QCOMPARE(end("a.txt"), "." "txt");
        QCOMPARE(end("a.tar.gz"), ".tar.gz");
        QCOMPARE(end(".bashrc"), "");
        QCOMPARE(end("no ending"), "");
        QCOMPARE(end("Mr. Smith"), "");
        QCOMPARE(end("dot."), "");
        QCOMPARE(end("v1.2.tar.zst"), ".tar.zst");
    }
    void freeNames() {
        QStringList there{"a.txt", "a 2.txt", "d.x", "b copy.txt"};
        const auto  taken = [&](const QString& n) { return there.contains(n); };
        QCOMPARE(Names::free("a.txt", false, taken), "a 3.txt");
        QCOMPARE(Names::free("new.txt", false, taken), "new.txt");
        QCOMPARE(Names::free("d.x", true, taken), "d.x 2");    // the dot of a folder is no ending
        QCOMPARE(Names::copyOf("b.txt", false, taken), "b copy 2.txt");
        QCOMPARE(Names::copyOf("b copy.txt", false, taken), "b copy 2.txt");
        QCOMPARE(Names::copyOf("c.tar.gz", false, taken), "c copy.tar.gz");
        const QString longest = QString(250, u'é').left(125) + ".txt"; // 254 bytes
        const auto    copy    = Names::copyOf(longest, false, taken);
        QVERIFY(copy.toUtf8().size() <= 255 && copy.endsWith(" copy.txt") && Names::wrong(copy).isEmpty());
    }
    void many() {
        const QDateTime          at(QDate(2026, 3, 4), QTime(5, 6, 7));
        const QList<Names::File> files{{"IMG_1.jpg", false, at}, {"IMG_2.JPG", false, at}, {"Folder.d", true, at}};
        const auto               run = [&](const QVariantMap& how) { return Names::renamed(files, how); };
        QCOMPARE(run({{"mode", "replace"}, {"find", "img_"}, {"with", "Trip "}}), (QStringList{"Trip 1.jpg", "Trip 2.JPG", "Folder.d"}));
        QCOMPARE(run({{"mode", "replace"}, {"find", "img_"}, {"with", "x"}, {"exact", true}}), (QStringList{"IMG_1.jpg", "IMG_2.JPG", "Folder.d"}));
        QCOMPARE(run({{"mode", "replace"}, {"find", ""}, {"with", "x"}}).first(), "IMG_1.jpg");
        QCOMPARE(run({{"mode", "add"}, {"text", "-old"}}), (QStringList{"IMG_1-old.jpg", "IMG_2-old.JPG", "Folder.d-old"}));
        QCOMPARE(run({{"mode", "add"}, {"text", "x"}, {"before", true}}).first(), "xIMG_1.jpg");
        QCOMPARE(run({{"mode", "count"}, {"base", "Trip "}, {"start", 9}, {"digits", 3}}), (QStringList{"Trip 009.jpg", "Trip 010.JPG", "Trip 011"}));
        QCOMPARE(run({{"mode", "date"}, {"base", "Trip "}}).first(), "Trip 2026-03-04 05.06.07.jpg");
        const auto none = [](const QString&) { return false; };
        QCOMPARE(Names::problems(files, {"a", "a", "b"}, none), (QStringList{"Several would get this name.", "Several would get this name.", ""}));
        QCOMPARE(Names::problems(files, {"IMG_2.JPG", "IMG_1.jpg", "taken"}, [](const QString& n) { return n == "taken"; }), (QStringList{"", "", "Something with this name is already there."}));
        QVERIFY(!Names::wrong("a/b").isEmpty() && !Names::wrong("..").isEmpty() && !Names::wrong(QString(300, 'a')).isEmpty() && Names::wrong("...").isEmpty());
    }

    void archives() {
        for (const auto& format : Archive::formats()) {
            Ground g;
            g.write("s/a \"quoted\"\nbreak é.txt", "nasty");
            g.write("s/-rf", "dash");
            g.write("s/@at", "at");
            g.write("s/dir/deep/file", QByteArray(200'000, 'z'));
            QFile::link("dir/deep/file", g.path("s/dir/link"));
            const auto was = Ground::portrait(g.path("s"));
            QStringList what;
            for (const auto& name : QDir(g.path("s")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot))
                what << g.path("s/" + name);
            const auto packed = act(::order(Order::Compress, what, g.path(), {"Pack"}, {{"format", format}}));
            if (!packed.troubles.isEmpty()) {
                qWarning() << format << "is not known to this bsdtar:" << packed.troubles;
                continue;
            }
            QCOMPARE(packed.made, QStringList{g.path("Pack." + format)});
            const auto out = act(::order(Order::Extract, packed.made));
            QCOMPARE(out.troubles, QStringList());
            QCOMPARE(out.made, QStringList{g.path("Pack")});
            QCOMPARE(Ground::apart(Ground::portrait(g.path("Pack")), was), QString());
            QCOMPARE(act(::order(Order::Extract, packed.made)).made, QStringList{g.path("Pack 2")});
            QVERIFY(g.clean());
            Watch watch;
            QVERIFY(Archive::contents(Files::bytes(packed.made.first()), watch).contains("-rf"));
            // One thing inside comes out as it is.
            const auto one = act(::order(Order::Compress, {g.path("s/dir")}, g.path(), {"dir"}, {{"format", format}}));
            QCOMPARE(act(::order(Order::Extract, one.made)).made, QStringList{g.path("dir")});
            undo(out);
            QVERIFY(!g.there("Pack"));
        }
        Ground g;
        g.write("broken.zip", "this is no archive");
        QCOMPARE(act(::order(Order::Extract, {g.path("broken.zip")})).troubles.size(), 1);
        QCOMPARE(QDir(g.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), QStringList{"broken.zip"});
        // One that wants to write outside.
        g.write("evil/x", "evil");
        Watch watch;
        Tools::run({"bsdtar", {"-c", "-P", "-s", ",evil/x,../../escaped,", "-f", g.path("evil.tar"), "-C", g.path(), "evil/x"}}, watch);
        g.folder("in/here");
        act(::order(Order::Extract, {g.path("evil.tar")}, g.path("in/here")));
        QVERIFY(!g.there("escaped") && !g.there("in/escaped"));
    }

    void table() {
        const auto png = Convert::targets({"image/png"});
        QStringList ids;
        for (const auto& t : png)
            ids << t.toMap()["id"].toString();
        QCOMPARE(ids, (QStringList{"jpg", "webp", "avif", "heic", "tiff", "gif", "bmp", "ico", "pdf"}));
        ids.clear();
        for (const auto& t : Convert::targets({"image/png", "image/svg+xml"})) // only what both can become
            ids << t.toMap()["id"].toString();
        QCOMPARE(ids, (QStringList{"jpg", "webp"}));
        QVERIFY(Convert::targets({"image/png", "audio/mpeg"}).isEmpty());
        QVERIFY(Convert::targets({"application/x-unknown"}).isEmpty() && Convert::targets({}).isEmpty());
        QCOMPARE(Convert::formOf("application/x-compressed-tar"), "tar.gz");
        QMimeDatabase db;                                      // what the table calls things is what the system calls them
        const QMap<QString, QString> samples{{"a.png", "png"}, {"a.jpg", "jpg"}, {"a.webp", "webp"}, {"a.heic", "heic"}, {"a.tif", "tiff"}, {"a.ico", "ico"}, {"a.svg", "svg"}, {"a.mp3", "mp3"}, {"a.m4a", "m4a"}, {"a.flac", "flac"},
                                             {"a.wav", "wav"}, {"a.ogg", "ogg"}, {"a.mp4", "mp4"}, {"a.mov", "mov"}, {"a.mkv", "mkv"}, {"a.webm", "webm"}, {"a.docx", "docx"}, {"a.odt", "odt"}, {"a.md", "md"}, {"a.html", "html"},
                                             {"a.txt", "txt"}, {"a.rtf", "rtf"}, {"a.epub", "epub"}, {"a.xlsx", "xlsx"}, {"a.ods", "ods"}, {"a.csv", "csv"}, {"a.pptx", "pptx"}, {"a.odp", "odp"}, {"a.pdf", "pdf"}, {"a.zip", "zip"}, {"a.7z", "7z"},
                                             {"a.tar.gz", "tar.gz"}, {"a.tar.zst", "tar.zst"}, {"a.avif", "avif"}, {"a.bmp", "bmp"}, {"a.gif", "gif"}};
        if (!db.mimeTypeForName("application/x-compressed-tar").isValid())
            QSKIP("this system has other names for the types than freedesktop.org");
        for (auto it = samples.begin(); it != samples.end(); ++it)
            QCOMPARE(it.key() + " " + Convert::formOf(db.mimeTypeForFile(it.key(), QMimeDatabase::MatchExtension).name()), it.key() + " " + it.value());
    }
    void arguments() {
        const auto has = [](const Tools::Call& c, const QStringList& part) {
            for (qsizetype i = 0; i + part.size() <= c.arguments.size(); ++i)
                if (c.arguments.mid(i, part.size()) == part)
                    return true;
            return false;
        };
        int pairs = 0;
        for (const auto& from : {"png", "gif", "svg", "pdf", "flac", "mp4", "gif", "docx", "md", "txt", "xlsx", "pptx", "zip", "rar"})
            for (const auto& to : {"png", "jpg", "webp", "avif", "heic", "tiff", "gif", "bmp", "ico", "pdf", "mp3", "m4a", "flac", "wav", "ogg", "opus", "mp4", "mov", "mkv", "webm", "docx", "odt", "md", "html", "txt", "rtf", "epub", "xlsx", "ods", "csv", "pptx", "odp", "zip", "7z", "tar.gz", "tar.zst"}) {
                const auto calls = Convert::plan(task(from, to));
                if (calls.isEmpty())
                    continue;
                ++pairs;
                QVERIFY(calls.size() <= 2);
                QVERIFY(calls.first().arguments.join('\n').contains("/n/in." + QString(from)));
                for (const auto& c : calls) {
                    QVERIFY(!QStringList({"sh", "bash", "env"}).contains(c.tool));
                    for (const auto& a : c.arguments)      // the title is never an argument of its own
                        QVERIFY2(!a.startsWith("-A title") && !a.isEmpty(), qPrintable(c.tool + " " + a));
                }
            }
        QVERIFY2(pairs > 60, qPrintable(QString::number(pairs)));
        auto t     = task("png", "jpg");
        t.quality  = 70;
        t.size     = 1024;
        t.metadata = false;
        const auto jpg = Convert::plan(t).first();
        QCOMPARE(jpg.arguments.last(), "/w/out.jpg");
        if (jpg.tool == "magick")
            QVERIFY(has(jpg, {"-quality", "70"}) && has(jpg, {"-resize", "1024x1024>"}) && has(jpg, {"+profile", "!icc,*"}));
        t      = task("mp4", "mp3");
        t.metadata = false;
        QVERIFY(has(Convert::plan(t).first(), {"-vn"}) && has(Convert::plan(t).first(), {"-map_metadata", "-1"}) && has(Convert::plan(t).first(), {"-i", "/n/in.mp4"}));
        QVERIFY(has(Convert::plan(task("flac", "mp3")).first(), {"-c:v", "copy"}));
        QCOMPARE(Convert::plan(task("md", "pdf")).size(), 2);
        QVERIFY(Convert::plan(task("png", "png")).isEmpty() && Convert::plan(task("mp3", "png")).isEmpty());
    }

    // The way through the queue, with scripts in place of the programs.
    void conversion() {
        Ground g;
        const auto script = [&](const QString& name, const QByteArray& text) {
            g.write("bin/" + name, "#!/bin/sh\nfor a in \"$@\"; do printf '%s\\n' \"$a\"; done > '" + Files::bytes(g.path("said")) + "'\n" + text);
            ::chmod(Files::bytes(g.path("bin/" + name)), 0755);
        };
        script("magick", "for out in \"$@\"; do :; done\ncat \"$1\" > \"$out\"\n");
        script("ffmpeg", "for out in \"$@\"; do :; done\nprintf 'out_time_us=5000000\\n'; printf made > \"$out\"\n");
        script("ffprobe", "echo 10.0\n");
        script("pdftoppm", "for out in \"$@\"; do :; done\nfor n in 1 2 10; do printf $n > \"$out-$n.png\"; done\n");
        script("pandoc", "echo 'pandoc: this is broken' >&2; exit 3\n");
        script("soffice", "while [ \"$1\" != --outdir ]; do shift; done\nmkdir \"$2/.profile\"; printf one > \"$2/in-Costs.csv\"; printf two > \"$2/in-Plan.csv\"\n");
        const auto path = qgetenv("PATH");
        qputenv("PATH", Files::bytes(g.path("bin")) + ":" + path);
        const auto become = [&](const QString& name, const QVariantMap& how) { return act(::order(Order::Convert, {g.path(name)}, {}, {}, how)); };
        const QByteArray picture = QByteArray::fromBase64("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==");

        g.write("-odd \"name\"\n%d[0].png", picture);
        auto out = become("-odd \"name\"\n%d[0].png", {{"to", "jpg"}, {"quality", 60}});
        QCOMPARE(out.troubles, QStringList());
        QCOMPARE(out.made, QStringList{g.path("-odd \"name\"\n%d[0].jpg")});
        QCOMPARE(g.read("-odd \"name\"\n%d[0].jpg"), picture);
        QCOMPARE(g.read("-odd \"name\"\n%d[0].png"), picture);
        QVERIFY(!g.read("said").contains("odd") && g.read("said").contains("-quality\n60\n"));
        QCOMPARE(become("-odd \"name\"\n%d[0].png", {{"to", "jpg"}}).made, QStringList{g.path("-odd \"name\"\n%d[0] 2.jpg")});
        QVERIFY(undo(out).troubles.isEmpty() && !g.there("-odd \"name\"\n%d[0].jpg"));

        g.write("s.flac", "fLaC");
        Deed deed;
        out = deed(::order(Order::Convert, {g.path("s.flac"), g.path("s.flac")}, {}, {}, {{"to", "opus"}}));
        QCOMPARE(out.made, QStringList{g.path("s.opus")});
        QCOMPARE(deed.watch.done.load() * 2, deed.watch.total.load()); // five of ten seconds
        script("dynos-render", "for out in \"$@\"; do :; done\nprintf 'out_time_us=10000000\\n'; printf made > \"$out\"\n");
        g.write("f.mkv", QByteArray::fromHex("1a45dfa3934282886d6174726f736b61"));
        QCOMPARE(become("f.mkv", {{"to", "mp4"}, {"quality", 85}, {"size", 720}, {"metadata", false}}).made, QStringList{g.path("f.mp4")});
        QVERIFY(g.read("said").startsWith("--progress\n--quality\n70\n--height\n720\n--no-metadata\n") && g.read("said").endsWith("out.mp4\n"));
        g.write("p.pdf", "%PDF-1.4");
        QCOMPARE(become("p.pdf", {{"to", "png"}}).made, QStringList{g.path("p")});
        QCOMPARE(QDir(g.path("p")).entryList(QDir::Files), (QStringList{"p 1.png", "p 10.png", "p 2.png"}));
        g.write("t.ods", "");
        QFile::remove(g.path("t.ods"));
        g.write("t.csv", "a,b");
        g.write("t.xlsx", "PK\x03\x04");
        QCOMPARE(become("t.xlsx", {{"to", "csv"}}).made, QStringList{g.path("t")});
        QCOMPARE(QDir(g.path("t")).entryList(QDir::Files | QDir::Hidden), (QStringList{"t Costs.csv", "t Plan.csv"}));
        g.write("d.html", "<html><h1>Title</h1></html>");
        QCOMPARE(become("d.html", {{"to", "docx"}}).troubles, QStringList{"pandoc: pandoc: this is broken"});
        QCOMPARE(become("d.html", {{"to", "mp3"}}).troubles.size(), 1);
        QFile::remove(g.path("said"));                         // it names the hidden folders
        QVERIFY(g.clean());
        qputenv("PATH", "/nowhere");
        QCOMPARE(become("s.flac", {{"to", "mp3"}}).troubles, QStringList{"ffmpeg is not installed."});
        QCOMPARE(Convert::targets({"audio/flac"}).first().toMap()["missing"].toString(), "ffmpeg is not installed.");
        qputenv("PATH", path);
    }
    void stoppingAProgram() {
        Ground g;
        g.write("bin/ffmpeg", "#!/bin/sh\nsleep 30 & wait\n");
        ::chmod(Files::bytes(g.path("bin/ffmpeg")), 0755);
        const auto path = qgetenv("PATH");
        qputenv("PATH", Files::bytes(g.path("bin")) + ":" + path);
        g.write("s.flac", "fLaC");
        Deed          deed;
        QElapsedTimer clock;
        clock.start();
        std::unique_ptr<QThread> user(QThread::create([&] { QThread::msleep(400); deed.watch.stopped = true; }));
        user->start();
        const auto out = deed(::order(Order::Convert, {g.path("s.flac")}, {}, {}, {{"to", "mp3"}}));
        user->wait();
        QVERIFY(out.stopped && out.steps.isEmpty() && clock.elapsed() < 5000 && g.clean());
        qputenv("PATH", path);
    }
};

QTEST_GUILESS_MAIN(ToolsTest)
#include "tools_test.moc"
