// What stands between the files and the window: the queue, thumbnails, details, places and what other programs say about
// disks, servers and apps. Those that are not here are replaced by what they would answer.
#include "../core/Tools.hpp"
#include "../model/Apps.hpp"
#include "../model/Bus.hpp"
#include "../model/Thumbs.hpp"
#include "../model/Vault.hpp"
#include "Ground.hpp"

#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QImage>
#include <QJsonDocument>
#include <QSignalSpy>

class ModelTest : public QObject {
    Q_OBJECT
    Ground& g;

    void age(const QString& name, int days) {
        QFile f(g.path(name));
        QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-days), QFileDevice::FileModificationTime));
    }

  public:
    explicit ModelTest(Ground& ground) : g(ground) {}

  private slots:
    void queueDoesAndUndoes() {
        const auto a = g.write("q/a.txt", "a"), in = g.folder("q/In");
        Queue      queue;
        QSignalSpy finished(&queue, &Queue::finished);
        queue.start("copy", {a}, in);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished[0][0].toStringList(), QStringList{in + "/a.txt"});
        QVERIFY(g.there("q/In/a.txt"));
        QCOMPARE(queue.undoText(), "Copy of “a.txt”");
        queue.undo();
        QTRY_COMPARE(finished.count(), 2);
        QVERIFY(!g.there("q/In/a.txt"));
        QCOMPARE(queue.undoText(), "");
        QCOMPARE(queue.redoText(), "Copy of “a.txt”");
        queue.redo();
        QTRY_COMPARE(finished.count(), 3);
        QVERIFY(g.there("q/In/a.txt"));
        QTRY_VERIFY(!queue.busy());

        // The same again: it asks, and waits for as long as it takes.
        g.write("q/a.txt", "new");
        QObject* asks = nullptr;
        connect(&queue, &Queue::asking, this, [&](QObject* job) { asks = job; });
        queue.start("copy", {a}, in);
        QTRY_VERIFY(asks);
        QCOMPARE(asks->property("question").toMap()["name"].toString(), "a.txt");
        QTest::qWait(300);
        QCOMPARE(g.read("q/In/a.txt"), "a");
        static_cast<Job*>(asks)->answer("replace", false);
        QTRY_COMPARE(finished.count(), 4);
        QCOMPARE(g.read("q/In/a.txt"), "new");

        QSignalSpy troubled(&queue, &Queue::troubled);
        queue.start("copy", {g.path("q/nothing")}, in);
        QTRY_COMPARE(troubled.count(), 1);
        QVERIFY(!troubled[0][0].toStringList().value(0).isEmpty());
    }
    void queueWaitsAndStops() {
        g.write("l/large.bin", QByteArray(300'000'000, 'x'));
        const auto in = g.folder("l/In");
        g.folder("l/quick");
        Queue queue;
        auto* job = queue.start("copy", {g.path("l/large.bin")}, in);
        job->pause(true);
        QTest::qWait(300);
        QVERIFY(queue.busy() && job->property("paused").toBool());
        queue.start("folder", {}, g.path("l/quick"), {"New"}); // what takes no time does not wait for it
        QTRY_VERIFY(g.there("l/quick/New"));
        job->pause(false);
        QSignalSpy finished(&queue, &Queue::finished);
        job->stop();
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(g.there("l/large.bin"));
        QVERIFY(QDir(in).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty() || g.there("l/In/large.bin")); // stopped or done, never half
        {
            Queue gone;                                        // closed in the middle
            gone.start("copy", {g.path("l/large.bin")}, g.folder("l/Other"));
            QTest::qWait(5);
        }
        QVERIFY(!g.portrait(g.path("l")).contains(".vault-part"));
        QDir(g.path("l")).removeRecursively();
    }

    void thumbnails() {
        // The example of the specification.
        QCOMPARE(QCryptographicHash::hash("file:///home/jens/photos/me.png", QCryptographicHash::Md5).toHex(), "c6ee772d9e49320e97ec29a7eb5b1697");
        QCOMPARE(Thumbs::uri("/home/jens/photos/me.png"), "file:///home/jens/photos/me.png");
        QCOMPARE(Thumbs::uri("/a b/é#?.png"), "file:///a%20b/%C3%A9%23%3F.png");
        QImage image(900, 450, QImage::Format_RGB32);
        image.fill(Qt::blue);
        const auto path = g.path("wide.png");
        QVERIFY(image.save(path));
        const auto small = Thumbs::small(path, "image/png", 128);
        QCOMPARE(small.size(), QSize(128, 64));
        const auto kept = QDir(g.path("../home/.cache/thumbnails/normal")).entryInfoList(QDir::Files);
        QCOMPARE(kept.size(), 1);
        const QImage shared(kept[0].filePath());
        QCOMPARE(shared.text("Thumb::URI"), QString::fromLatin1(Thumbs::uri(path)));
        QCOMPARE(shared.text("Thumb::MTime"), QString::number(QFileInfo(path).lastModified().toSecsSinceEpoch()));
        QCOMPARE(QFile::permissions(kept[0].filePath()) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        QImage red(10, 10, QImage::Format_RGB32);              // another program may have made it: then we show that one
        red.fill(Qt::red);
        red.setText("Thumb::MTime", shared.text("Thumb::MTime"));
        QVERIFY(red.save(kept[0].filePath()));
        QCOMPARE(Thumbs::small(path, "image/png", 100).pixelColor(5, 5), QColor(Qt::red));
        image.fill(Qt::green);
        QVERIFY(image.save(path));
        age("wide.png", 2);                                    // changed since: made again
        QCOMPARE(Thumbs::small(path, "image/png", 100).pixelColor(5, 5), QColor(Qt::green));
        const auto broken = g.write("broken.png", "no picture");
        QVERIFY(Thumbs::small(broken, "image/png", 128).isNull());
        QCOMPARE(QDir(g.path("../home/.cache/thumbnails/fail/dynos-vault")).entryList(QDir::Files).size(), 1); // and never tried again
        QCOMPARE(Thumbs::url("small", "/a.txt", "text/plain", 1), "");
    }
    void details() {
        Details d;
        const auto ready = [&] { return !d.property("busy").toBool(); };
        d.open(g.write("n/letter.txt", "Dear mayor,\nthe bridge holds."), false);
        QTRY_VERIFY(ready());
        QCOMPARE(d.property("view").toString(), "text");
        QCOMPARE(d.property("text").toString(), "Dear mayor,\nthe bridge holds.");
        d.add("SHA-256");
        QTRY_COMPARE(d.property("sums").toMap()["SHA-256"].toString(), QCryptographicHash::hash("Dear mayor,\nthe bridge holds.", QCryptographicHash::Sha256).toHex());
        d.open(g.write("n/old.txt", "caf\xe9"), false);        // not UTF-8
        QTRY_VERIFY(ready());
        QCOMPARE(d.property("text").toString(), "café");
        d.open(g.write("n/code.cpp", "int a = 1; // <b>"), false);
        QTRY_VERIFY(ready());
        QVERIFY(d.property("coloured").toBool() && d.property("text").toString().contains("//&nbsp;&lt;b&gt;"));
        d.open(g.path("wide.png"), false);
        QTRY_VERIFY(ready());
        QCOMPARE(d.property("ratio").toDouble(), 2.0);
        g.write("n/deep/a", QByteArray(1500, 'x'));
        d.open(g.path("n"), false);
        QTRY_VERIFY(ready());
        QTRY_VERIFY2(d.property("sizeText").toString().endsWith("in 5 items"), qPrintable(d.property("sizeText").toString()));
        const auto facts = QString::fromUtf8(QJsonDocument::fromVariant(Details::media(R"({"streams":[{"codec_type":"video","codec_name":"h264","width":1920,"height":1080,"avg_frame_rate":"30000/1001","disposition":{"attached_pic":0}},
            {"codec_type":"audio","codec_name":"aac","sample_rate":"48000","channels":2}],"format":{"duration":"3725.4","bit_rate":"4500000","tags":{"TITLE":"Bridge"}}})")).toJson(QJsonDocument::Compact));
        for (const auto* part : {"\"Bridge\"", "1:02:05", "1920 × 1080", "H264", "29.97 per second", "AAC, 48 kHz, stereo", "4500 kbit/s"})
            QVERIFY2(facts.contains(part), qPrintable(facts));
    }

    void drives() {
        const auto object = [](const char* path) { return QDBusObjectPath(path); };
        const auto block  = [&](const char* name, const char* usage, bool system, qint64 size) { return QVariantMap{{"HintSystem", system}, {"HintIgnore", false}, {"IdUsage", usage}, {"IdLabel", name}, {"HintName", ""}, {"Size", size}, {"Drive", QVariant::fromValue(object("/d/stick"))}}; };
        const auto files  = [](const QByteArrayList& at) { return QVariantMap{{"MountPoints", QVariant::fromValue(at)}}; };
        const QString BLOCK = "org.freedesktop.UDisks2.Block", FILES = "org.freedesktop.UDisks2.Filesystem", DRIVE = "org.freedesktop.UDisks2.Drive";
        const DriveObjects objects{
            {object("/d/stick"), {{DRIVE, {{"ConnectionBus", "usb"}, {"Ejectable", true}}}}},
            {object("/b/sda1"), {{BLOCK, block("HOLIDAY", "filesystem", false, 32'000'000'000)}, {FILES, files({QByteArray("/run/media/u/HOLIDAY\0", 21)})}}},
            {object("/b/sda2"), {{BLOCK, block("", "filesystem", false, 8'000'000'000)}, {FILES, files({})}}},
            {object("/b/sda3"), {{BLOCK, block("swap", "other", false, 1)}}},
            {object("/b/sdb1"), {{BLOCK, block("DYNOS_202612", "filesystem", false, 6'000'000'000)}, {FILES, files({QByteArray("/run/archiso/bootmnt\0", 21)})}}},
            {object("/b/nvme0n1p2"), {{BLOCK, block("root", "filesystem", true, 1)}, {FILES, files({QByteArray("/\0", 2)})}}},
        };
        const auto all = Drives::read(objects);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].name, "HOLIDAY");
        QCOMPARE(all[0].mount, "/run/media/u/HOLIDAY");
        QCOMPARE(all[0].glyph, "usb");
        QVERIFY(all[0].ejects);
        QCOMPARE(all[1].name, "8 GB Disk");
        QCOMPARE(all[1].mount, "");
    }
    void servers() {
        const auto all = Network::read("Drive(0): Disk\n  Type: GProxyDrive\n  Volume(0): HOLIDAY\n    activation_root=file:///run/media/u/HOLIDAY\nVolume(1): Pixel 7\n  Type: GProxyVolume (GProxyVolumeMonitorMTP)\n  activation_root=mtp://Google_Pixel_7/\n"
                                       "  Mount(0): Pixel 7 -> mtp://Google_Pixel_7/\nMount(1): music on nas -> smb://nas/music/\n");
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].name, "Pixel 7");
        QVERIFY(all[0].mounted);
        QCOMPARE(all[1].uri, "smb://nas/music/");
        QVERIFY(Network::known("smb://nas/music") && !Network::known("http://nas/") && !Network::known("smb://"));
    }
    void macApps() {                                           // a folder of theirs is one thing here
        g.write("mac/Great.app/Contents/Info.plist", "<plist/>");
        g.write("mac/notes.app/text.txt", "only a folder with a strange name");
        const auto great = Entries::of(g.path("mac/Great.app")), notes = Entries::of(g.path("mac/notes.app"));
        QVERIFY(great && !great->folder && great->group == "app");
        QCOMPARE(Say::kind(*great), "Mac app");
        QVERIFY(notes && notes->folder);
    }
    void apps() {
        g.write("../home/.local/share/applications/writer.desktop", "[Desktop Entry]\nName=Writer\nMimeType=text/plain;\nExec=writer %F\n[Desktop Action x]\nName=Wrong\n");
        g.write("../home/.local/share/applications/code.desktop", "[Desktop Entry]\nName=Code\nMimeType=text/x-c++src;text/plain;\n");
        g.write("../home/.local/share/applications/hidden.desktop", "[Desktop Entry]\nName=Hidden\nMimeType=text/plain;\nNoDisplay=true\n");
        g.write("../home/.config/mimeapps.list", "[Default Applications]\ntext/plain=writer.desktop;\n");
        const auto all = Apps::forType("text/plain");
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].toMap()["name"].toString(), "Writer");
        QVERIFY(all[0].toMap()["standard"].toBool());
        QCOMPARE(all[1].toMap()["name"].toString(), "Code");
        QCOMPARE(Apps::standard("text/plain"), "writer.desktop");
        QCOMPARE(Apps::standard("text/x-c++src"), "writer.desktop"); // the list has its say before the apps have theirs
        g.write("../home/.config/mimeapps.list", "[Default Applications]\ntext/plain=hidden.desktop;\n");
        QCOMPARE(Apps::standard("text/plain"), "hidden.desktop");
    }

    void anArchiveIsOpened() {                                 // what is in it comes beside it, as by the menu
        g.write("z/in/a.txt", "a");
        g.write("z/plain.txt");
        Watch watch;
        Tools::run({"bsdtar", {"-c", "-f", g.path("z/a.zip"), "--format=zip", "-C", g.path("z/in"), "a.txt"}}, watch);
        g.write("../home/.local/share/applications/org.dynos.Vault.desktop", "[Desktop Entry]\nName=Vault\nMimeType=inode/directory;\nExec=dynos-vault %U\n");
        g.write("../home/.local/share/applications/other.desktop", "[Desktop Entry]\nName=Other\nMimeType=application/zip;\nExec=true %F\n");
        g.write("../home/.config/mimeapps.list", "[Default Applications]\ninode/directory=org.dynos.Vault.desktop\napplication/zip=other.desktop\n");
        Vault v;
        QVERIFY(!v.unpack(g.path("z/a.zip")));                 // another app has them
        g.write("../home/.config/mimeapps.list", "[Default Applications]\ninode/directory=org.dynos.Vault.desktop\napplication/zip=org.dynos.Vault.desktop\n");
        QVERIFY(!v.unpack(g.path("z/in")) && !v.unpack(g.path("z/plain.txt")) && !v.unpack(g.path("z/gone.zip")) && !v.jobs()->busy());
        v.open({g.path("z/a.zip")});
        QTRY_VERIFY(!v.jobs()->busy());
        QCOMPARE(g.read("z/a.txt"), "a");
        QCOMPARE(v.jobs()->undoText(), "Extract of “a.zip”");
        QSignalSpy wanted(&v, &Vault::wanted);                 // and from another app, in a window
        Instance(v).Open({g.path("z/a.zip")});
        QCOMPARE(wanted[0][1].toStringList(), QStringList{g.path("z/a.zip")});
        QTRY_VERIFY(!v.jobs()->busy());
        QCOMPARE(g.read("z/a 2.txt"), "a");
    }

    void places() {
        Places     p;
        QSignalSpy changed(&p, &Places::changed);
        const auto rows = [&](const QString& id) {
            QStringList all;
            for (const auto& s : p.sections())
                if (s.toMap()["id"] == id)
                    for (const auto& r : s.toMap()["rows"].toList())
                        all << r.toMap()["name"].toString();
            return all;
        };
        QCOMPARE(rows("recent"), QStringList{"Recents"});
        QCOMPARE(rows("places").first(), "Home");
        QCOMPARE(rows("places").last(), "Trash");
        QCOMPARE(rows("places"), (QStringList{"Home", "Computer", "Trash"}));
        QCOMPARE(rows("tags").size(), 7);
        const auto one = g.folder("One"), two = g.folder("Two");
        p.addFavourite(one);
        p.addFavourite(two, 0);
        QCOMPARE(rows("favourites").first(), "Two");
        QCOMPARE(rows("favourites").last(), "One");
        p.addFavourite(one, 0);                                // again: to another place
        QCOMPARE(rows("favourites").mid(0, 2), (QStringList{"One", "Two"}));
        p.dropFavourite(one);
        p.dropFavourite(two);
        QVERIFY(!rows("favourites").contains("One"));
        p.save("Large films", "search:{}");
        QCOMPARE(rows("searches"), QStringList{"Large films"});
        p.forget("search:{}");
        QCOMPARE(rows("searches"), QStringList());
        QVERIFY(changed.count() >= 7);
    }
    void clipboard() {
        Vault      v;
        const auto a = g.write("v/a.txt", "a");
        const auto in = g.folder("v/In");
        QVERIFY(!v.canPaste());
        v.copy({a}, true);
        QVERIFY(v.canPaste());
        QCOMPARE(v.property("cut").toStringList(), QStringList{a});
        v.paste(in);
        QTRY_VERIFY(g.there("v/In/a.txt") && !g.there("v/a.txt"));
        QVERIFY(!v.canPaste());                                // moved: there is nothing left to paste
        QCOMPARE(v.usual({in + "/a.txt"}, g.path("v")), "move");
        QSignalSpy finished(v.jobs(), &Queue::finished);
        v.take({QUrl::fromLocalFile(in + "/a.txt").toString()}, g.path("v"), "copy");
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(g.there("v/In/a.txt") && g.there("v/a.txt"));
        const auto names = v.renamed({g.path("v/a.txt")}, {{"mode", "replace"}, {"find", "a"}, {"with", "In"}, {"exact", true}});
        QCOMPARE(names[0].toMap()["to"].toString(), "In.txt");
        QCOMPARE(v.way(g.path()).first().toMap()["name"].toString(), "Computer");
        QCOMPARE(v.query(v.search({{"root", "/a"}, {"text", "ü \"b\""}}))["text"].toString(), "ü \"b\"");
    }
    void othersAskForAWindow() {
        Vault      v;
        QSignalSpy wanted(&v, &Vault::wanted), info(&v, &Vault::infoWanted);
        const auto a = g.write("o/a b.txt"), b = g.write("o/b.txt"), url = QUrl::fromLocalFile(a).toString(QUrl::FullyEncoded);
        FileManager1 manager(v);
        Instance     instance(v);
        manager.ShowItems({url, QUrl::fromLocalFile(b).toString()}, "");
        QCOMPARE(wanted.count(), 1);                           // one window for both
        QCOMPARE(wanted[0][0].toString(), g.path("o"));
        QCOMPARE(wanted[0][1].toStringList(), (QStringList{a, b}));
        manager.ShowFolders({QUrl::fromLocalFile(g.path("o")).toString(), "http://example.org/"}, "");
        QCOMPARE(wanted.count(), 2);
        manager.ShowItemProperties({url}, "");
        QCOMPARE(info[0][0].toStringList(), QStringList{a});
        instance.Open({});
        QCOMPARE(wanted.last()[0].toString(), QString());       // the settings say where it begins
        instance.Open({b});
        QCOMPARE(wanted.last()[1].toStringList(), QStringList{b});
        QSignalSpy look(&v, &Vault::lookWanted);
        instance.Look({url});
        QCOMPARE(look[0][0].toString(), a);
        // What the desktop asks for: each of it is a job, and nothing that cannot be taken back is one.
        const auto to = g.path("o/Folder");
        const auto there = [&](const char* name) { return QFileInfo::exists(g.path("o") + '/' + name); };
        instance.Do("folder", {}, g.path("o"), {"Folder"});
        QTRY_VERIFY(QFileInfo(to).isDir() && !v.jobs()->busy());
        instance.Do("copy", {url}, to, {});
        QTRY_VERIFY(there("Folder/a b.txt") && !v.jobs()->busy());
        QVERIFY(there("a b.txt"));
        instance.Do("take", {QUrl::fromLocalFile(b).toString()}, to, {});
        QTRY_VERIFY(there("Folder/b.txt") && !there("b.txt") && !v.jobs()->busy()); // on the same disk it moves
        instance.Do("rename", {url}, "", {"c.txt"});
        QTRY_VERIFY(there("c.txt") && !there("a b.txt") && !v.jobs()->busy());
        instance.Do("duplicate", {g.path("o/c.txt")}, g.path("o"), {});
        QTRY_COMPARE(QDir(g.path("o")).entryList({"c*.txt"}).size(), 2);
        QTRY_VERIFY(!v.jobs()->busy());
        for (const auto* no : {"delete", "empty", "convert", "nonsense"}) {
            QTest::ignoreMessage(QtWarningMsg, qPrintable(QStringLiteral("Vault: %1 cannot be done").arg(no)));
            instance.Do(no, {g.path("o/c.txt")}, g.path("o"), {});
        }
        // Undone by the next Vault, for the first one has ended in between.
        const auto file = g.path("deeds"), portrait = QDir(g.path("o")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).join('|');
        instance.Do("rename", {g.path("o/c.txt")}, "", {"d.txt"});
        QTRY_VERIFY(there("d.txt") && !v.jobs()->busy());
        v.jobs()->keepIn(file);
        QVERIFY(QMetaObject::invokeMethod(qApp, "aboutToQuit"));
        QVERIFY(QFileInfo(file).isFile() && !(QFile::permissions(file) & (QFile::ReadGroup | QFile::ReadOther)));
        {
            Vault    next;
            Instance other(next);
            next.jobs()->keepIn(file);
            QVERIFY(!QFileInfo::exists(file) && next.jobs()->undoText() == v.jobs()->undoText() && !next.jobs()->undoText().isEmpty());
            other.Do("undo", {}, "", {});
            QTRY_VERIFY(!next.jobs()->busy() && there("c.txt"));
            QCOMPARE(QDir(g.path("o")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).join('|'), portrait);
            other.Do("redo", {}, "", {});
            QTRY_VERIFY(!next.jobs()->busy() && there("d.txt") && !there("c.txt"));
            other.Do("undo", {}, "", {});
            QTRY_VERIFY(!next.jobs()->busy() && there("c.txt"));
        }
        g.write("deeds", "not one of ours");
        {
            Vault next;
            next.jobs()->keepIn(file);
            QVERIFY(next.jobs()->undoText().isEmpty() && !QFileInfo::exists(file));
        }
        QTest::ignoreMessage(QtWarningMsg, "Vault: move cannot be done");
        instance.Do("move", {g.path("o/c.txt")}, g.path("nowhere"), {});
        QVERIFY(!v.jobs()->busy() && there("c.txt"));
        QCOMPARE(Bus::absolute({"trash:", "x", "file:///a%20b"}), (QStringList{"trash:", QDir::current().absoluteFilePath("x"), "/a b"}));
    }
    // The same over a real bus: dbus-run-session -- vault-model-test, with VAULT_BUS=1.
    void overTheBus() {
        if (!qEnvironmentVariableIsSet("VAULT_BUS"))
            QSKIP("only on a bus of its own (VAULT_BUS)");
        QVERIFY(!Bus::handedOver({}));                         // nobody is there yet: we are the first
        Vault      v;
        QSignalSpy wanted(&v, &Vault::wanted);
        Bus::serve(v);
        const auto   other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "other");
        QDBusMessage show  = QDBusMessage::createMethodCall("org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowFolders");
        show << QStringList{QUrl::fromLocalFile(g.path()).toString()} << QString();
        auto answer = other.asyncCall(show);
        QTRY_COMPARE(wanted.count(), 1);
        QDBusMessage open = QDBusMessage::createMethodCall("org.dynos.Vault", "/org/dynos/Vault", "org.dynos.Vault", "Open");
        open << QStringList{g.path()};
        other.asyncCall(open);
        QTRY_COMPARE(wanted.count(), 2);
    }
};

int main(int argc, char** argv) { return onGround<ModelTest>(argc, argv); }
#include "model_test.moc"
