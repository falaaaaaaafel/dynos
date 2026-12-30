// What a program writes, and what the screen shows then. The second half is a program that means harm.
#include "Check.hpp"

#include <random>

static void letters() {
    Board b(10, 4);
    b.say("hello\r\nworld");
    IS(b.all(), "hello/world");
    IS(b.at(), "1,5");
    b.say("\x1b[2;3H\x1b[31;1;4:3mX\x1b[0;2;38;2;1;2;3;48;5;200mY\x1b[m");
    IS(b.all(), "hello/woXYd");
    SAME(b.cell(1, 2).style.fg, Ink::named(1));
    OK(b.cell(1, 2).style.has(Paint::Bold));
    SAME(int(b.cell(1, 2).style.under()), int(Paint::Curly));
    SAME(b.cell(1, 3).style.fg, Ink::rgb(1, 2, 3));
    SAME(b.cell(1, 3).style.bg, Ink::named(200));
    OK(b.cell(1, 3).style.has(Paint::Dim) && !b.cell(1, 3).style.has(Paint::Bold));
    OK(b.cell(1, 4).style == Paint{});
    b.say("\x1b[H\x1b[38:2::9:8:7;58:5:4;4:5;9;53mz\x1b[22;24;29;39;55;59mz\x1b[38;5mq\x1b[m");
    SAME(b.cell(0, 0).style.fg, Ink::rgb(9, 8, 7));
    SAME(b.cell(0, 0).style.line, Ink::named(4));
    SAME(int(b.cell(0, 0).style.under()), int(Paint::Dashed));
    OK(b.cell(0, 0).style.has(Paint::Strike) && b.cell(0, 0).style.has(Paint::Overline));
    OK(b.cell(0, 1).style == Paint{});

    Board w(6, 3);                 // wide letters, marks, and halves that may not stay
    w.say("a\xe4\xbd\xa0" "b");
    SAME(uint(w.cell(0, 1).rune), 0x4f60u);
    SAME(uint(w.cell(0, 2).rune), uint(Rune::TAIL));
    IS(w.row(0), QString::fromUtf8("a你b"));
    w.say("\x1b[1;3HX");
    IS(w.row(0), "a Xb");
    w.say("\x1b[2;1He\xcc\x81o\xcc\x88");
    IS(w.row(1), QString::fromUtf8("e\xcc\x81o\xcc\x88"));
    w.say("\x1b[3;6H\xe4\xbd\xa0"); // does not fit: it goes to the next row
    IS(w.row(2), QString::fromUtf8("你"));

    Board k(10, 3);                // what is drawn with letters of the DEC set
    k.say("\x1b(0lqk\x1b(B x\x1b[3b");
    IS(k.row(0), QString::fromUtf8("┌─┐ xxxx"));
    k.say("\x1b[2;1H\x1b[41m\x1b[K\x1b[m");
    SAME(k.cell(1, 9).style.bg, Ink::named(1));
}

static void moving() {
    Board b(5, 4);
    b.say("1\r\n2\r\n3\r\n4\r\n5");
    IS(b.all(), "2/3/4/5");
    SAME(b.screen.history().rows(), 1);
    b.say("\x1b[2;3r\x1b[3;1H\nX");     // only the middle scrolls
    IS(b.all(), "2/4/X/5");
    b.say("\x1b[r\x1b[2;1H\x1b[L");
    IS(b.all(), "2//4/X");
    b.say("\x1b[2;1H\x1b[M\x1b[2;1Habcde\x1b[2;2H\x1b[2P\x1b[@");
    IS(b.all(), "2/a de/X");
    b.say("\x1b[?1049h");
    IS(b.all(), "");
    b.say("\x1b[Hfull");
    IS(b.all(), "full");
    SAME(b.screen.history().rows(), 1);
    b.say("\x1b[?1049l");
    IS(b.all(), "2/a de/X");
    b.say("\x1b[3J");
    SAME(b.screen.history().rows(), 0);

    Board s(8, 3);                 // the colours of DECSC are those of now
    s.say("\x1b[2;31m\x1b" "7\x1b[0;32m\x1b[2;2Ha\x1b" "8b");
    SAME(s.cell(0, 0).style.fg, Ink::named(1));
    OK(s.cell(0, 0).style.has(Paint::Dim));
}

static void strings() {
    Board b(20, 5);
    b.say("\x1b]0;My title\x07\x1b]7;file://box/home/a%20b\x1b\\");
    IS(b.titles.join('|'), "My title");
    IS(b.folders.join('|'), "box:/home/a b");
    b.say("\x1b]8;id=1;https://dynos.org\x1b\\link\x1b]8;;\x1b\\ no");
    IS(b.screen.link(b.cell(0, 1).style.link), "https://dynos.org");
    SAME(b.cell(0, 5).style.link, 0u);
    b.say("\x1b]52;c;aGVsbG8=\x07");
    IS(b.clipboard, "hello");
    b.say("\x1b]9;Done\x07\x1b]777;notify;A;B\x07\x1b]9;4;1;50\x07");
    IS(b.news.join('/'), "|Done/A|B");
    b.answers.clear();
    b.say("\x1b]52;c;?\x07\x1b[21t\x1b]0;\x07");
    SAME(b.answers, QByteArray()); // neither the clipboard nor the title can be asked for
    b.say("\x1b]11;?\x07");
    SAME(b.answers, QByteArray("\x1b]11;rgb:0000/0000/0000\x1b\\"));
    b.answers.clear();
    b.say("\x1b[6n\x1b[?2026$p\x1b[?2026h\x1b[?2026$p");
    SAME(b.answers, QByteArray("\x1b[1;8R\x1b[?2026;2$y\x1b[?2026;1$y"));
    OK(b.screen.modes().sync);
    b.say("\x1b[?2026l\x1b[?1h\x1b=\x1b[?2004h\x1b[?1002h\x1b[?1006h");
    OK(!b.screen.modes().sync && b.screen.modes().cursorKeys && b.screen.modes().keypad && b.screen.modes().bracketed);
    b.answers.clear();
    b.screen.mouseMove(2, 3, VTERM_MOD_NONE);
    b.screen.mouseButton(1, true, VTERM_MOD_NONE);
    b.screen.mouseMove(2, 4, VTERM_MOD_NONE);
    b.screen.mouseButton(1, false, VTERM_MOD_NONE);
    b.screen.mouseButton(4, true, VTERM_MOD_CTRL);
    SAME(b.answers, QByteArray("\x1b[<0;4;3M\x1b[<32;5;3M\x1b[<0;5;3m\x1b[<80;5;3M"));
    b.say("\x1b" "c");
    OK(!b.screen.modes().cursorKeys && !b.screen.modes().mouse);
}

static void commands() {
    Board b(20, 6);
    b.say("\x1b]133;A\x07$ \x1b]133;B\x07ls\r\n\x1b]133;C;cmdline_url=ls%20-l\x07one\r\ntwo\r\n\x1b]133;D;1\x07\x1b]133;A\x07$ \x1b]133;B\x07");
    SAME(b.screen.commands().size(), size_t(2));
    const Command c = b.screen.commands()[0];
    IS(c.text, "ls -l");
    SAME(c.exit, 1);
    const Paper paper(b.screen);
    IS(paper.text(c.output, c.end), "one\ntwo\n");
    IS(paper.text(c.typed, c.output), "ls\n");
    b.screen.fold(c.output.line, c.end.line, true);
    IS(b.roll(), "$ ls/$");
    b.screen.resize(10, 4);
    IS(b.roll(), "$ ls/$");
    for (int i = 0; i < 9; ++i)
        b.say("\r\nx");
    IS(b.roll(), "$ ls/$/x/x/x/x/x/x/x/x/x");
    b.screen.fold(c.output.line, c.end.line, false);
    IS(b.roll(), "$ ls/one/two/$/x/x/x/x/x/x/x/x/x");
    b.say("\r\n\x1b]133;A\x07$ \x1b]133;B\x07");
    b.screen.clear();
    IS(b.roll(), "$");
    IS(b.at(), "0,2");
    SAME(b.screen.commands().size(), size_t(1));
}

static void pictures() {
    Board       b(40, 8);
    const char* ask = "\x1b]7717;portrait;4;30;dynOS;Newton 1.0;Disk;1 of 2;Load;83 %25;Note;a%3Bb%1B\x1b\\";
    b.say(QByteArray("a\r\n") + ask + "\n\nb\r\n");
    SAME(b.screen.pictures().size(), size_t(1));
    const Picture p = b.screen.pictures()[0];
    OK(p.at == b.screen.place(1, 0) && p.rows == 4 && p.needs == 30);
    SAME(p.words, (QStringList{"dynOS", "Newton 1.0", "Disk", "1 of 2", "Load", "83 %", "Note", "a;b"}));
    b.say(QByteArray(12, '\n') + "end");
    b.screen.resize(20, 8);
    SAME(b.screen.pictures()[0].at.line, p.at.line);   // it goes away with its line and comes back with it
    b.say("\x1b[H");
    b.say(ask);
    b.say(ask);
    SAME(b.screen.pictures().size(), size_t(2));       // one for each line
    b.say("\x1b[H\x1b[2J\x1b[3J");
    SAME(b.screen.pictures().size(), size_t(0));       // `clear` takes all
    for (const char* wrong : {"portrait;4;30;a;b", "portrait;4;30;a;b;c", "portrait;2;30;a;b;c;d", "portrait;99;30;a;b;c;d", "portrait;4;0;a;b;c;d", "portrait;x;y;a;b;c;d", "landscape;4;30;a;b;c;d", ""})
        b.say(QByteArray("\x1b]7717;") + wrong + "\x07");
    b.say(QByteArray("\x1b[?1049h") + ask + "\x1b[?1049l");
    SAME(b.screen.pictures().size(), size_t(0));
    for (int i = 0; i < 200; ++i)
        b.say(QByteArray(ask) + "\r\n");
    OK(b.screen.pictures().size() <= 50);
}

// ---- harm -------------------------------------------------------------------------------------------------
static void hostile() {
    const auto alive = [](const QByteArray& bytes, const char* what, int cols = 20, int rows = 5) {
        Board b(cols, rows);
        b.say(bytes);
        b.say("\x1b\\\x18\x1b" "cstill here");
        same(b.roll().remove('/').endsWith("still here") || b.all() == "re", true, what, __LINE__);
    };
    alive("\x1b[" + QByteArray("1;").repeated(5000) + "m", "a sequence with too many numbers");
    alive("\x1b[" + QByteArray("1;").repeated(20) + "H", "and one that libvterm would take");
    alive("\x1b[1;1\n" + QByteArray(";1").repeated(100) + "H", "with a new line in it");
    alive("\x1b\n[" + QByteArray("1;").repeated(100) + "H", "an ESC that waits");
    alive("\x1b\xc3\xa9[" + QByteArray("1;").repeated(100) + "H", "an ESC before a letter");
    alive("\x1b[5b", "repeat nothing");
    alive("\x1b#8\x1b[99999b", "repeat after the test picture");
    alive(QByteArray("\xc2\x9b").repeated(2000) + "\x1bH\t", "control characters as UTF-8");
    alive("e" + QByteArray("\xcc\x81").repeated(100000), "a hundred thousand marks");
    alive("\x1b[99999999999999999999A\x1b[2147483647;2147483647H", "huge numbers");
    alive("\x1b]0;" + QByteArray(3000000, 'a'), "a title without an end");
    alive("\x1bP" + QByteArray(3000000, 'a'), "a string without an end");
    alive("\x1b]52;c;" + QByteArray("QUJD").repeated(700000) + "\x07", "a huge clipboard");
    alive("\x1b]8;;" + QByteArray(100000, 'x') + "\x07 \x1b]7;http://x/\x07", "a huge link");
    alive("\x1b[?69h\x1b[3;2s\x1b[10;20s\x1b[5;5r\x1b[L\x1b[M\x1b[S\x1b[T\x1b['}\x1b['~", "margins");
    alive("\xe4\xbd\xa0\xe4\xbd\xa0\x1b[99999@", "two columns", 2, 1);

    Board b(20, 50);               // what no longer exists after the window got smaller
    b.say("\x1b[40;50r\x1b[45;1H\x1b" "7\x1b[?1049h\x1b[45;5H");
    b.screen.resize(10, 5);
    b.say("\n\n\n\x1bM\x1bM\x1b" "8text that is long\n\n\x1b[?1049ltext that is long enough\n\n\n");
    b.screen.resize(2, 1);
    b.say("\xe4\xbd\xa0xyz\n");
    b.screen.resize(300, 100);
    b.say("\x1b" "cfine");
    IS(b.row(0), "fine");

    Board t(20, 3);                // text for people stays text
    t.say("\x1b]2;a\nb\xc2\x9b" "31m\xe2\x80\xae" "c\x07");
    IS(t.titles.join(""), "ab31mc");
    t.say("\x1b[?2004h");
    SAME(t.screen.paste("ls\x1b[201~\nrm -rf\xc2\x9b" "201~\r\n"), QByteArray("\x1b[200~ls[201~\rrm -rf201~\r\x1b[201~"));

    Board small(20, 12);           // a saved place that is no longer there
    small.say("\x1b[9;15H\x1b" "7\x1b[H");
    small.screen.resize(4, 1);
    small.say("\x1b" "8");
    IS(small.at(), "0,3");
    small.screen.clear();

    std::mt19937 dice(1642);       // noise, half of it out of the pieces of sequences
    const QByteArrayList parts = {"\x1b[", "\x1b]", ";", "?", "\x07", "\x1b\\", "h", "l", "m", "H", "r", "J", "K", "L", "M", "P", "@", "X", "S", "T", "b", "\n", "\r", "\t", "\x1b" "7", "\x1b" "8", "\x1b" "c", "1049", "69", "133;A", "133;C", "133;D", "7717;portrait;4;30;a;b;c;d", "8;;x", "\xe4\xbd\xa0", "\xf0\x9f\x98\x80", "\xcc\x81", "\xc2\x9b", "s", "99", "3", "1", "0", "2026", ":", "$p", "!p", "\x1b#8", "\x1b(0", " q", "\x18"};
    QElapsedTimer clock;
    clock.start();
    Board n(33, 12, 500);
    for (int i = 0; i < 400000; ++i) {
        if (dice() % 2)
            n.say(parts[dice() % parts.size()]);
        else
            n.say(QByteArray(1, char(dice())));
        if (i % 97 == 0)
            n.screen.resize(int(dice() % 60), int(dice() % 30));
        if (i % 501 == 0) {
            const Paper paper(n.screen);
            paper.text({paper.first(), 0}, {paper.end(), 0});
            const qint64 from = paper.first() + dice() % 40, to = paper.first() + dice() % 40; // one after the other, so that it is the same everywhere
            n.screen.fold(from, to, dice() % 2);
        }
        if (i % 1003 == 0)
            n.screen.clear();
    }
    n.say("\x18\x1b\\\x1b" "calive");
    OK(n.row(0).startsWith("al"));
    std::cout << "noise: " << clock.elapsed() << " ms" << std::endl;
}

int main() {
    letters();
    moving();
    strings();
    commands();
    pictures();
    hostile();
    return result();
}
