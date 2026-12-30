// The text after it was written: other widths, what has scrolled away, copying, searching, picking, and the keyboard.
#include "../src/Finder.hpp"
#include "../src/Keys.hpp"
#include "../src/Pick.hpp"
#include "Check.hpp"

#include <random>

static void reflow() {
    Board b(10, 4);
    b.say("abcdefghijklmno\r\nxyz\r\n$ ");
    IS(b.all(), "abcdefghij/klmno/xyz/$");
    b.screen.resize(5, 4);
    IS(b.roll(), "abcde/fghij/klmno/xyz/$");
    IS(b.at(), "3,2");
    b.screen.resize(20, 4);
    IS(b.roll(), "abcdefghijklmno/xyz/$");
    b.say("ls");
    IS(b.row(b.screen.cursor().row), "$ ls");

    Board w(6, 3);                 // a wide letter goes to the next row as a whole
    w.say("ab\xe4\xbd\xa0\xe4\xbd\xa0\xe4\xbd\xa0");
    w.screen.resize(5, 3);
    IS(w.roll(), QString::fromUtf8("ab你/你你"));
    w.screen.resize(3, 3);
    IS(w.roll(), QString::fromUtf8("ab/你/你/你"));
    w.screen.resize(12, 3);
    IS(w.roll(), QString::fromUtf8("ab你你你"));

    Board a(10, 4);                // while a full screen program runs
    a.say("0123456789abc\r\n$ \x1b[?1049h\x1b[Hvim");
    a.screen.resize(5, 4);
    IS(a.all(), "vim");
    a.say("\x1b[?1049l");
    IS(a.roll(), "01234/56789/abc/$");
    IS(a.at(), "3,2");

    // Any width and back again leaves the text as it was.
    std::mt19937 dice(7);
    Board        r(80, 24);
    QStringList  lines;
    for (int i = 0; i < 300; ++i) {
        QString line;
        for (unsigned k = dice() % 200; k; --k)
            line += dice() % 9 ? QString(QChar('a' + int(dice() % 26))) : QString::fromUtf8("你");
        lines << line;
        r.say((i ? "\r\n" : "") + line.toUtf8());
    }
    for (const int cols : {31, 7, 200, 2, 80, 79, 133, 80})
        r.screen.resize(cols, 5 + int(dice() % 40));
    const Paper p(r.screen);
    IS(p.text({p.first(), 0}, {p.end(), 0}).trimmed(), lines.join('\n').trimmed());
    for (int row = 0; row < int(p.rows()) - 24; row += 13) {
        int col;
        SAME(p.rowOf(p.at(row, 0), &col), qint64(row));
        SAME(col, 0);
    }
}

static void history() {
    QElapsedTimer clock;
    clock.start();
    Board b(80, 24);
    for (int i = 0; i < 120000; ++i)
        b.say("\x1b[32m" + QByteArray::number(i) + "\x1b[m the quick brown fox jumps over the lazy dog and goes on\r\n");
    const History& h = b.screen.history();
    std::cout << "120000 lines in " << clock.restart() << " ms, " << (h.end() - h.first()) << " kept in " << h.bytes() / 1024 << " KiB" << std::endl;
    OK(h.end() - h.first() >= 100000 && h.end() - h.first() < 100600);
    OK(h.bytes() < 16u << 20);
    b.screen.resize(37, 24);
    std::cout << "another width in " << clock.nsecsElapsed() / 1000 << " µs" << std::endl;
    const Paper p(b.screen);
    IS(p.text({p.end() - 2, 0}, {p.end() - 2, 30}).section(' ', 1, 3), "the quick brown");

    Board z(100, 10);              // one line without an end, and colours that never repeat
    for (int i = 0; i < 3000; ++i)
        z.say(QByteArray(10000, 'x'));
    OK(z.screen.history().bytes() < 70u << 20);
    QByteArray rainbow;
    for (int i = 0; i < 100000; ++i)
        rainbow += "\x1b[48;2;" + QByteArray::number(i % 251) + ';' + QByteArray::number(i % 241) + ';' + QByteArray::number(i % 239) + "m ";
    for (int i = 0; i < 80; ++i)
        z.say(rainbow);
    std::cout << "8 million cells of colour: " << z.screen.history().bytes() / 1024 << " KiB" << std::endl;
    OK(z.screen.history().bytes() < 80u << 20);
}

static void copying() {
    Board b(12, 5);
    b.say("one two   \r\nlong line that goes on\r\n\x1b[1;31mred & <b>\x1b[m end");
    const Paper p(b.screen);
    IS(p.text({0, 4}, {1, 4}), "two\nlong");
    IS(p.text({1, 5}, {1, 100}), "line that goes on");
    IS(p.text({0, 50}, {1, 1}), "\nl");
    IS(p.text({2, 0}, {9, 0}), "red & <b> end\n");
    Palette colours;
    colours.named[1] = 0xffcc0000;
    OK(p.html({2, 0}, {2, 9}, colours).contains("<span style=\"color:#cc0000;font-weight:bold\">red &amp; &lt;b&gt;</span>"));
    Board w(20, 2);
    w.say("a\xf0\x9f\x98\x80" "b\xe4\xbd\xa0" "c");
    const Paper q(w.screen);
    IS(q.text({0, 1}, {0, 4}), QString::fromUtf8("😀b"));
    IS(q.text({0, 5}, {0, 7}), QString::fromUtf8("你c")); // the right half counts as the letter
}

static void finding() {
    Board b(30, 4);
    for (int i = 0; i < 1000; ++i)
        b.say("line " + QByteArray::number(i) + " Alpha\r\n");
    Finder     f;
    const auto all = [&] { while (f.step(b.screen, 5)) {} return f.hits().size(); };
    IS(f.look("alpha", false, false), "");
    SAME(all(), size_t(1000));
    OK(std::is_sorted(f.hits().begin(), f.hits().end()));
    b.say("alpha");
    SAME(all(), size_t(1001));
    b.say("\r\x1b[K");
    SAME(all(), size_t(1000));
    f.look("alpha", false, true);
    SAME(all(), size_t(0));
    f.look("ne 99\\d ", true, false);
    SAME(all(), size_t(10));
    SAME(f.hits()[0].cells, 7);
    OK(!f.look("(", true, false).isEmpty());
    f.look("a|", true, false);      // matches nothing at all in many places
    SAME(all(), size_t(2000));
    b.screen.clear();
    SAME(all(), size_t(0));
    f.look("(a+)+$", true, false);  // a pattern that never ends by itself
    b.say(QByteArray(3000, 'a') + "b");
    all();
}

static void picking() {
    const auto pick = [](const char* text, const char* on, int kind, const char* wanted) {
        const QString line = QString::fromUtf8(text);
        const Pick    p    = thingAt(line, int(line.indexOf(QString::fromUtf8(on))));
        same(int(p.kind), kind, text, __LINE__);
        same(p.text, QString::fromUtf8(wanted), text, __LINE__);
        return p;
    };
    pick("see https://a.org/x_(y)?q=1.", "org", Pick::Link, "https://a.org/x_(y)?q=1");
    pick("(https://a.org/x)", "org", Pick::Link, "https://a.org/x");
    pick("open ~/a/b.txt, now", "a/b", Pick::File, "~/a/b.txt");
    const Pick p = pick("src/Main.cpp:12:7: error", "Main", Pick::File, "src/Main.cpp");
    SAME(p.row, 12);
    SAME(p.col, 7);
    pick("it weighs 12.5 kg today", "2.5", Pick::Number, "12.5 kg");
    pick("speed -3e8 m/s", "3e8", Pick::Number, "-3e8 m/s");
    pick("just words here", "words", Pick::Nothing, "");
    pick("the end.", "end", Pick::Nothing, "");
    IS(wordAt("foo snake_case-x bar", 6).text, "snake_case-x");
    IS(wordAt("a ===== b", 4).text, "=====");
}

static void keys() {
    Screen::Modes m;
    const auto    key = [&](int k, Held h = {}, const char* text = "", bool pad = false) { return bytesOf(k, h, QString::fromUtf8(text), pad, m); };
    const Held    ctrl{.control = true}, alt{.option = true}, shift{.shift = true}, command{.command = true};
    SAME(key(Qt::Key_A, {}, "a"), QByteArray("a"));
    SAME(key(Qt::Key_C, ctrl, "\x03"), QByteArray("\x03"));
    SAME(key(Qt::Key_C, command, "c"), QByteArray());
    SAME(key(Qt::Key_Space, ctrl, " "), QByteArray(1, '\0'));
    SAME(key(Qt::Key_BracketLeft, ctrl), QByteArray("\x1b"));
    SAME(key(Qt::Key_Slash, ctrl), QByteArray("\x1f"));
    SAME(key(Qt::Key_B, alt, "∫"), QByteArray("\x1b" "b"));
    SAME(key(Qt::Key_B, {.option = true, .control = true}), QByteArray("\x1b\x02"));
    SAME(key(Qt::Key_Backspace), QByteArray("\x7f"));
    SAME(key(Qt::Key_Backspace, alt), QByteArray("\x1b\x7f"));
    SAME(key(Qt::Key_Return, shift), QByteArray("\r"));
    SAME(key(Qt::Key_Backtab, shift), QByteArray("\x1b[Z"));
    SAME(key(Qt::Key_Up), QByteArray("\x1b[A"));
    SAME(key(Qt::Key_Right, alt), QByteArray("\x1b[1;3C"));
    SAME(key(Qt::Key_F1), QByteArray("\x1bOP"));
    SAME(key(Qt::Key_F5, shift), QByteArray("\x1b[15;2~"));
    SAME(key(Qt::Key_Delete), QByteArray("\x1b[3~"));
    SAME(key(Qt::Key_Eacute, {}, "é"), QByteArray("é"));
    SAME(key(Qt::Key_Shift, shift), QByteArray());
    m.cursorKeys = m.keypad = true;
    SAME(key(Qt::Key_Up), QByteArray("\x1bOA"));
    SAME(key(Qt::Key_5, {}, "5", true), QByteArray("\x1bOu"));
    SAME(key(Qt::Key_5, {}, "5"), QByteArray("5"));
    m.otherKeys = 2;
    SAME(key(Qt::Key_Return, shift), QByteArray("\x1b[27;2;13~"));
    SAME(key(Qt::Key_I, ctrl), QByteArray("\x1b[27;5;105~"));
}

int main() {
    reflow();
    history();
    copying();
    finding();
    picking();
    keys();
    return result();
}
