// The ground the tests stand on: a home of their own in a temporary folder, and short words for what they do with it.
#pragma once
#include "../core/Files.hpp"
#include "../core/Order.hpp"
#include "../core/Tags.hpp"
#include "../core/Trash.hpp"
#include <QDirIterator>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSettings>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

inline const QString NASTY = "a \"quoted\" 'name'\nwith a break $HOME `x` \\ é.txt";

class Ground {
  public:
    Ground() {
        qputenv("HOME", Files::bytes(m_dir.path() + "/home"));
        qputenv("XDG_DATA_HOME", Files::bytes(m_dir.path() + "/home/.local/share"));
        qputenv("XDG_CACHE_HOME", Files::bytes(m_dir.path() + "/home/.cache"));
        qputenv("XDG_STATE_HOME", Files::bytes(m_dir.path() + "/home/.local/state"));
        qputenv("XDG_CONFIG_HOME", Files::bytes(m_dir.path() + "/home/.config"));
        qputenv("COPYFILE_DISABLE", "1");                      // the Mac's bsdtar would add files of its own
        QDir().mkpath(m_dir.path() + "/home");
        QDir().mkpath(m_dir.path() + "/t");
    }
    QString path(const QString& name = {}) const { return m_dir.path() + "/t" + (name.isEmpty() ? "" : "/" + name); }

    QString write(const QString& name, const QByteArray& text = "x") const {
        QDir().mkpath(QFileInfo(path(name)).path());
        QFile f(path(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size())
            qFatal("cannot write %s", qPrintable(name));
        return path(name);
    }
    QString folder(const QString& name) const { QDir().mkpath(path(name)); return path(name); }
    QByteArray read(const QString& name) const {
        QFile f(path(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(nothing)");
    }
    // A folder with one of everything.
    void everything() const {
        write("from/plain.txt", "plain");
        write("from/" + NASTY, "nasty");
        write("from/-rf", "dash");
        write("from/@at", "at");
        write("from/deep/er/file.bin", QByteArray(3'000'000, 'z'));
        folder("from/empty");
        write("from/locked/inside.txt", "locked");
        QFile::link("nowhere/at/all", path("from/broken"));
        QFile::link("plain.txt", path("from/link"));
        QFile::link(path("outside"), path("from/out"));
        write("outside/precious.txt", "precious");
        ::chmod(Files::bytes(path("from/plain.txt")), 0640);
        ::chmod(Files::bytes(path("from/locked/inside.txt")), 0400);
        ::chmod(Files::bytes(path("from/locked")), 0500);
        const timespec times[2] = {{1000000000, 0}, {1234567890, 123456789}};
        ::utimensat(AT_FDCWD, Files::bytes(path("from/plain.txt")), times, 0);
        ::utimensat(AT_FDCWD, Files::bytes(path("from/deep")), times, 0);
    }
    bool there(const QString& name) const { return Files::look(Files::bytes(path(name))); }

    // Everything below a folder in one text: names, kinds, permissions, targets and contents.
    static QByteArray portrait(const QString& root) {
        QStringList  lines;
        QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const auto  path = it.next();
            struct stat s;
            Files::look(Files::bytes(path), &s);
            QByteArray what = S_ISDIR(s.st_mode) ? "/" : S_ISLNK(s.st_mode) ? "-> " + Files::bytes(QFileInfo(path).readSymLink()) : QByteArray();
            if (QFile f(path); S_ISREG(s.st_mode) && f.open(QIODevice::ReadOnly))
                what = f.readAll();
            lines << path.mid(root.size()) + " " + QString::number(s.st_mode & 07777, 8) + " " + what + " " + Tags::of(path).join(',');
        }
        lines.sort();
        return lines.join('\n').toUtf8();
    }
    static QString apart(const QByteArray& a, const QByteArray& b) { // the first line that differs
        const auto x = a.split('\n'), y = b.split('\n');
        for (qsizetype i = 0; i < qMax(x.size(), y.size()); ++i)
            if (x.value(i) != y.value(i))
                return QString::fromUtf8(x.value(i) + " | " + y.value(i));
        return {};
    }
    QByteArray portrait() const { return portrait(path()); }
    bool clean() const { return !portrait().contains(".vault-part"); } // nothing unfinished lies around

  private:
    QTemporaryDir m_dir;
};

// Carries an order out at once; asked, it gives the prepared answer.
struct Deed {
    Watch   watch;
    int     asked = 0;
    Outcome operator()(const Order& order, Reply reply = {}) {
        watch.ask = [this, reply](const Clash&) { ++asked; return reply; };
        return carryOut(order, watch);
    }
};
inline Outcome act(const Order& order, Reply reply = {}) { Deed deed; return deed(order, reply); }
inline Outcome undo(const Outcome& done) { return act({.verb = Order::Reverse, .what = {}, .into = {}, .names = {}, .how = {}, .steps = done.steps, .title = {}}); }
inline Order order(Order::Verb verb, const QStringList& what, const QString& into = {}, const QStringList& names = {}, const QVariantMap& how = {}) { return {verb, what, into, names, how, {}, {}}; }

// A test of what needs an application: without a screen, and with settings and apps of its own.
template <class Test> int onGround(int argc, char** argv) {
    Ground ground;
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("CFFIXED_USER_HOME", qgetenv("HOME"));             // the home of a Mac
    qputenv("XDG_DATA_DIRS", qgetenv("HOME") + "/share");      // no app of this computer
    QDir().mkpath(Files::text(qgetenv("HOME")) + "/share");
    QFile::link("/usr/share/mime", Files::text(qgetenv("HOME")) + "/share/mime"); // but the types of files, which Linux keeps there
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, Files::text(qgetenv("HOME")) + "/.config");
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("dynos");
    QCoreApplication::setApplicationName("vault");
    Test test(ground);
    return QTest::qExec(&test, argc, argv);
}
