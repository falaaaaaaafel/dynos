// `spectrum` on a made-up computer: what it knows, what it writes, and what it asks Quantum to draw.
#include "../spectrum/Facts.hpp"
#include "../src/Pty.hpp"
#include "Check.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>

static void put(const QString& root, const char* path, const QByteArray& text) {
    const QString at = root + '/' + path;
    QDir().mkpath(QFileInfo(at).path());
    QFile f(at);
    OK(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
}

static void computer(const QString& root) {
    put(root, "etc/os-release", "NAME=\"dynOS\"\nVERSION=\"1.0 (Newton)\"\nID=dynos\n");
    put(root, "proc/uptime", "11520.53 80000.12\n");
    put(root, "proc/meminfo", "MemTotal:        7990000 kB\nMemFree: 900000 kB\nMemAvailable:    4700000 kB\n");
    put(root, "proc/cpuinfo", QByteArray("processor\t: 0\nmodel name\t: Intel(R) Core(TM) i5-8257U CPU @ 1.40GHz\ncpu cores\t: 4\n").repeated(8));
    put(root, "proc/sys/kernel/osrelease", "7.1.4-arch1-1\n");
    put(root, "sys/class/dmi/id/product_name", "MacBookPro15,4\n");
    put(root, "var/lib/pacman/local/ALPM_DB_VERSION", "9\n");
    put(root, "var/lib/pacman/local/dynos-hyprland-0.57.2-3/desc", "");
    put(root, "var/lib/pacman/local/zsh-5.9-5/desc", "");
    const QString battery = root + "/sys/class/power_supply/BAT0/";
    for (const auto& [name, value] : std::initializer_list<std::pair<const char*, const char*>>{
             {"type", "Battery"}, {"status", "Discharging"}, {"capacity", "83"}, {"voltage_now", "11900000"}, {"current_now", "520000"}, {"charge_now", "4050000"}, {"charge_full", "4880000"}})
        put(battery, name, value);
}

static QString say(const std::string& s) { return QString::fromStdString(s); }

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QString    program = app.arguments().value(1);
    QTemporaryDir    folder;
    computer(folder.path());

    IS(say(lasting(59 * 60)), "59 min");
    IS(say(lasting(11520)), "3 h 12 min");
    IS(say(lasting(90000)), "1 day 1 h");
    IS(say(amount(8.18e9)), "7.6 GB");
    IS(say(shortened("Intel(R) Core(TM) i5-8257U CPU @ 1.40GHz")), "Core i5-8257U");
    IS(say(shortened("AMD Ryzen 7 5800X 8-Core Processor")), "Ryzen 7 5800X");
    const auto fact = [facts = factsOf(folder.path().toStdString())](const char* name) {
        for (const Fact& f : facts.rows)
            if (f.name == name)
                return say(f.value + (f.note.empty() ? "" : ", " + f.note));
        return QString();
    };
    IS(fact("System"), "dynOS 1.0 Newton");
    IS(fact("Computer"), "MacBook Pro 13-inch, 2019");
    IS(fact("Memory"), "3.1 of 7.6 GB");
    IS(fact("Desktop"), "DynoShell, Hyprland 0.57.2");
    IS(fact("Battery"), "83 %, 7 h 47 min at 6.2 W");
    IS(fact("Display"), "");

    // Into a file: the text alone.
    QProcess plain;
    plain.start(program, {"--root", folder.path()});
    OK(plain.waitForFinished());
    const QString text = QString::fromUtf8(plain.readAll());
    SAME(text.count('\n'), 6);
    OK(text.startsWith("dynOS Newton 1.0\nComputer    MacBook Pro 13-inch\nProcessor   Core i5, 4 cores\nMemory      3.1 of 7.6 GB\nDisk"));
    OK(text.endsWith("\nBattery     83 %\n") && !text.contains('\x1b'));
    QProcess all;
    all.start(program, {"--all", "--root", folder.path()});
    OK(all.waitForFinished() && all.readAll().contains("Processor   Core i5-8257U, 8 threads"));
    for (const QString& mine : {qEnvironmentVariable("USER"), qEnvironmentVariable("HOME"), QSysInfo::machineHostName()})
        OK(mine.isEmpty() || !text.contains(mine));

    // In Quantum: a picture, over rows that say the same.
    QTimer tick;
    tick.start(10);
    const auto seen = [&](int cols, int rows, const char* who, const std::function<void(const Board&)>& look) {
        Board board(cols, rows);
        Pty   pty;
        bool  over = false;
        pty.heard  = [&](const char* data, size_t n) { board.screen.feed(data, n); };
        QObject::connect(&pty, &Pty::ended, [&](int) { over = true; });
        IS(pty.start({program, "--root", folder.path()}, "/", {"PATH=/usr/bin:/bin", "TERM=xterm-256color", "COLORTERM=truecolor", QString("TERM_PROGRAM=") + who}, cols, rows), "");
        QElapsedTimer clock;
        clock.start();
        while (!over && clock.elapsed() < 5000)
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 20);
        OK(over);
        look(board);
    };
    seen(100, 30, "Quantum", [](const Board& b) {
        SAME(b.screen.pictures().size(), size_t(1));
        const Picture p = b.screen.pictures().empty() ? Picture{} : b.screen.pictures()[0];
        OK(p.at == b.screen.place(0, 0) && p.rows == 10 && p.words.size() == 12);
        IS(p.words.mid(0, 4).join('|'), "dynOS|Newton 1.0|Computer|MacBook Pro 13-inch");
        IS(b.row(1).trimmed(), "dynOS Newton 1.0");     // what is drawn can be copied
        IS(b.row(6).trimmed(), "Battery     83 %");
        IS(b.at(), "10,0");
        for (int y = 0; y < p.rows; ++y)
            OK(b.row(y).size() <= p.needs);
    });
    for (const auto& [cols, who] : {std::pair(60, "Quantum"), std::pair(100, "another")})
        seen(cols, 30, who, [](const Board& b) {            // too narrow, or not Quantum
            SAME(b.screen.pictures().size(), size_t(0));
            IS(b.row(0), "dynOS Newton 1.0");
            IS(b.row(3), "Memory      3.1 of 7.6 GB");
        });
    return result();
}
