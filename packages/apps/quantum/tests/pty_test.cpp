// A real shell in a real pseudo terminal.
#include "../src/Pty.hpp"
#include "Check.hpp"

#include <QCoreApplication>
#include <QTimer>
#include <sys/resource.h>

static long kilobytes() {
    rusage use{};
    getrusage(RUSAGE_SELF, &use);
#ifdef Q_OS_MACOS
    return use.ru_maxrss / 1024;
#else
    return use.ru_maxrss;
#endif
}

struct Shell {
    Board board{80, 24};
    Pty   pty;
    int   status = -1;
    size_t bytes = 0;
    Shell(const QStringList& command) {
        pty.heard = [this](const char* data, size_t n) { bytes += n; board.screen.feed(data, n); };
        QObject::connect(&pty, &Pty::ended, [this](int s) { status = s; });
        IS(pty.start(command, "/", {"PATH=/usr/bin:/bin", "TERM=xterm-256color", "HOME=/tmp", "PS1=$ "}, 80, 24), "");
    }
    bool until(const std::function<bool()>& there, int most = 5000) {
        QElapsedTimer clock;
        clock.start();
        while (!there() && clock.elapsed() < most) {
            pty.write(board.answers);
            board.answers.clear();
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 20);
        }
        return there();
    }
};

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTimer           tick; // so that waiting for events ends
    tick.start(10);
    {
        Shell s({"/bin/sh"});
        OK(s.until([&] { return s.board.all().contains("$"); }));
        s.pty.write("stty size; tty; pwd; echo $TERM\r");
        OK(s.until([&] { return s.board.all().contains("/xterm-256color/"); }));
        OK(s.board.all().contains("/24 80/") && s.board.all().contains("/dev/"));
        s.board.screen.resize(100, 30);
        s.pty.resize(100, 30, 1000, 600);
        s.pty.write("stty size\r");
        OK(s.until([&] { return s.board.all().contains("/30 100/"); }));
        s.pty.write("sleep 100\r");
        OK(s.until([&] { return s.board.all().endsWith("$ sleep 100") && s.pty.foreground() != s.pty.child(); }));
        s.until([] { return false; }, 200); // between fork and exec the shell's own child would swallow it
        s.pty.write("\x03");       // Control-C is a letter like any other, the terminal makes a signal of it
        OK(s.until([&] { return s.pty.foreground() == s.pty.child(); }));
        s.pty.write("exit 7\r");
        OK(s.until([&] { return s.status >= 0; }));
        SAME(s.status, 7);
        OK(!s.pty.running());
    }
    {
        Shell s({"/bin/sh", "-c", "printf 'last words'; kill -9 $$"});
        OK(s.until([&] { return s.status >= 0; }));
        SAME(s.status, 137);
        IS(s.board.row(0), "last words");
    }
    {
        Shell s({"/bin/sh", "-c", "sleep 100 & exit 0"}); // what is left behind does not hold the window
        OK(s.until([&] { return s.status >= 0; }, 2000));
        SAME(s.status, 0);
    }
    {
        Pty p;
        OK(p.start({"no-such-program"}, "/", {}, 80, 24).contains("no-such-program"));
    }
    {
        const long    before = kilobytes(); // `yes`, as fast as it can
        Shell         s({"/usr/bin/yes", "a flood of words that nobody will ever read"});
        QElapsedTimer clock, turn;
        clock.start();
        qint64 longest = 0;
        turn.start();
        QTimer beat;
        QObject::connect(&beat, &QTimer::timeout, [&] { longest = std::max(longest, turn.restart()); });
        beat.start(0);
        s.until([] { return false; }, 6000);
        std::cout << "yes: " << s.bytes / 1000000 / 6 << " MB/s, memory grew " << (kilobytes() - before) / 1024 << " MiB, longest wait of the window " << longest << " ms" << std::endl;
        OK(kilobytes() - before < 60 << 10);
        OK(longest < 250);     // 5 to 8 on a quiet computer; the one that builds packages may be busy
        s.pty.write("\x03");
        OK(s.until([&] { return s.status >= 0; }));
        SAME(s.status, 130);
    }
    return result();
}
