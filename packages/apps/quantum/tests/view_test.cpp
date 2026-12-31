// What stands between the screen and the window: the page as an item, the shells, the command line, the drawn boxes, and
// the scripts of the window. Without a display.
#include "../src/Boxes.hpp"
#include "../src/Host.hpp"
#include "../src/Probe.hpp"
#include "../src/Term.hpp"
#include "Check.hpp"

#include <QDir>
#include <QGuiApplication>
#include <QClipboard>
#include <QProcess>
#include <QQuickRenderControl>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <algorithm>
#include <unistd.h>

static const QString SOURCE = QUANTUM_SOURCE; // packages/apps/quantum

static bool until(const std::function<bool()>& there, int most = 8000) {
    QElapsedTimer clock;
    clock.start();
    while (!there() && clock.elapsed() < most)
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 20);
    return there();
}

// ---- a page with a session that says only what the test says --------------------------------------------------
struct Stand {
    static constexpr int GUTTER = 10;
    QQuickRenderControl control;
    QQuickWindow        window{&control};
    Session             session{{"/bin/sh", "-c", "sleep 60"}, "/", {}};
    Term                term;
    QStringList         typed, opened;
    double              wide = 0, high = 0;
    Stand(int cols, int rows) {
        term.setParentItem(window.contentItem());
        QObject::connect(&term, &Term::typed, [this](const QByteArray& b) { typed << QString::fromUtf8(b); });
        QObject::connect(&term, &Term::opened, [this](const QString& kind, const QString& text) { opened << kind + ":" + text; });
        term.setPad(0);
        term.setGutter(GUTTER);
        term.setSession(&session);
        term.QQuickItem::setSize({100, 100});
        control.polishItems();
        wide = term.cell().width(), high = term.cell().height();
        term.QQuickItem::setSize({cols * wide + GUTTER + 0.5, rows * high + 0.5});
        control.polishItems();
        term.forceActiveFocus();
    }
    void say(const QByteArray& b) {
        session.screen().feed(b.data(), size_t(b.size()));
        emit session.output();
        control.polishItems();
    }
    void mouse(QEvent::Type type, double col, double row, Qt::KeyboardModifiers with = {}, Qt::MouseButton button = Qt::LeftButton) {
        const QPointF at(col * wide + GUTTER, row * high);
        QMouseEvent   e(type, at, at, at, button, type == QEvent::MouseButtonRelease ? Qt::NoButton : button, with);
        QCoreApplication::sendEvent(&term, &e);
        control.polishItems();
    }
    void drag(double col, double row, double toCol, double toRow, Qt::KeyboardModifiers with = {}) {
        mouse(QEvent::MouseButtonPress, col, row, with);
        mouse(QEvent::MouseMove, toCol, toRow, with);
        mouse(QEvent::MouseButtonRelease, toCol, toRow, with);
    }
    void key(int key, Qt::KeyboardModifiers with = {}, const QString& text = {}) {
        QKeyEvent e(QEvent::KeyPress, key, with, text);
        QCoreApplication::sendEvent(&term, &e);
        control.polishItems();
    }
};

// ⌘T makes a page under the pointer while ⌘ is still held: it is asked for a link before it was ever laid out.
static void early() {
#ifdef Q_OS_MACOS
    const auto command = Qt::ControlModifier;
#else
    const auto command = Qt::MetaModifier;
#endif
    QQuickRenderControl control;
    QQuickWindow        window(&control);
    Session             session({"/bin/sh", "-c", "sleep 60"}, "/", {});
    Term                term;
    term.setParentItem(window.contentItem());
    term.setSession(&session);
    term.QQuickItem::setSize({100, 100});
    QHoverEvent e(QEvent::HoverMove, QPointF(50, 50), QPointF(50, 50), QPointF(20, 20), command);
    QCoreApplication::sendEvent(&term, &e);
    SAME(term.grid(), QSize(0, 0));
}

static void page() {
    Stand s(30, 5);
    SAME(s.term.grid(), QSize(30, 5));
    s.say("first line of all\r\nsee https://a.org/b_(c).\r\n12.5 kg here\r\n\xe4\xb8\xad\xe6\x96\x87 wide\r\n");
    s.drag(0.1, 0.5, 4.9, 0.5);
    IS(s.term.selected(), "first");
    s.drag(6.1, 0.5, 7.9, 1.5);
    IS(s.term.selected(), "line of all\nsee http");
    s.drag(6.1, 0.5, 8.5, 2.5, Qt::AltModifier); // a block
    IS(s.term.selected(), "lin\ntps\ng h");
    s.drag(1.6, 3.5, 5.6, 3.5);           // from the middle of a wide letter: never half of it
    OK(s.term.selected().contains(QString::fromUtf8("\xe6\x96\x87")));
    s.mouse(QEvent::MouseButtonPress, 8, 0.5);
    s.mouse(QEvent::MouseButtonRelease, 8, 0.5);
    s.mouse(QEvent::MouseButtonPress, 8, 0.5);
    s.mouse(QEvent::MouseButtonDblClick, 8, 0.5);
    s.mouse(QEvent::MouseButtonRelease, 8, 0.5);
    IS(s.term.selected(), "line");
    s.mouse(QEvent::MouseButtonPress, 8, 0.5); // and once more: the line
    s.mouse(QEvent::MouseButtonRelease, 8, 0.5);
    IS(s.term.selected().trimmed(), "first line of all");
    s.mouse(QEvent::MouseButtonDblClick, 1, 2.5);
    s.mouse(QEvent::MouseButtonRelease, 1, 2.5);
    IS(s.term.selected(), "12.5 kg");
    s.term.copy(false);
    IS(QGuiApplication::clipboard()->text(), "12.5 kg");
#ifdef Q_OS_MACOS
    const auto command = Qt::ControlModifier, control = Qt::MetaModifier;
#else
    const auto command = Qt::MetaModifier, control = Qt::ControlModifier;
#endif
    s.drag(6, 1.5, 6, 1.5, command);
    IS(s.opened.value(0), "link:https://a.org/b_(c)");
    s.key(Qt::Key_C, control, "\x03");    // Control goes to the shell, Command never
    IS(s.typed.value(0), "\x03");
    s.key(Qt::Key_C, command, "c");
    SAME(s.typed.size(), 1);

    // What is read stays where it is while new lines come.
    for (int i = 0; i < 50; ++i)
        s.say("line " + QByteArray::number(i) + "\r\n");
    SAME(s.term.position(), s.term.limit());
    s.term.setPosition(20 * s.high);
    s.say("more\r\nand more\r\n");
    SAME(s.term.position(), 20 * s.high);
    OK(s.term.limit() > s.term.position());
    s.key(Qt::Key_A, {}, "a");            // typing goes back to the end
    SAME(s.term.position(), s.term.limit());

    s.term.look("line 1\\d", true, false);
    until([&] { return !s.term.found()["busy"].toBool(); });
    SAME(s.term.found()["count"].toInt(), 10);
    const double at = s.term.step(-1);
    OK(at >= 0 && at < s.term.limit());
    s.term.look("(", true, false);
    OK(!s.term.found()["wrong"].toString().isEmpty());
    s.term.look("", false, false);

    // Prompts, output and folding.
    s.say("\x1b]133;A\x07$ \x1b]133;B\x07ls\r\n\x1b]133;C;cmdline_url=ls\x07one\r\ntwo\r\n\x1b]133;D;1\x07\x1b]133;A\x07$ \x1b]133;B\x07");
    SAME(s.term.marks().size(), 2);
    const QVariantMap mark = s.term.marks().value(0).toMap();
    SAME(mark["exit"].toInt(), 1);
    IS(s.term.output(mark["line"].toDouble()), "one\ntwo\n");
    const double limit = s.term.limit();
    s.term.fold(mark["line"].toDouble());
    s.control.polishItems();
    SAME(s.term.limit(), limit - 2 * s.high);
    s.term.fold(mark["line"].toDouble());
    s.control.polishItems();
    SAME(s.term.limit(), limit);

    // The alternate screen: no scrolling there, the wheel is for the program.
    s.say("\x1b[?1049h\x1b[Hfull");
    OK(s.term.full());
    SAME(s.term.limit(), 0.0);
    s.say("\x1b[?1049l");
    OK(!s.term.full());
    SAME(s.term.limit(), limit);

    // A page that nobody sees draws nothing, whatever a program says. All of it is there when it comes back.
    int frames = 0;
    QObject::connect(&s.control, &QQuickRenderControl::sceneChanged, [&] { ++frames; });
    s.term.setVisible(false);
    s.control.polishItems();
    frames = 0;
    for (int i = 0; i < 10; ++i)
        s.say("unseen\r\n");
    SAME(frames, 0);
    s.term.setVisible(true);
    s.control.polishItems();
    OK(s.term.limit() > limit);
    SAME(s.term.position(), s.term.limit());
}

// ---- shells: they tell where commands begin and end, without a change to the files of the user ---------------
static void shell(const QString& name) {
    const QString program = QStandardPaths::findExecutable(name);
    if (program.isEmpty())
        return void(std::cout << name.toStdString() << ": not on this computer, not tested" << std::endl);
    QTemporaryDir home;
    for (const char* file : {".zshrc", ".bashrc"}) { // the user has a prompt of their own
        QFile f(home.filePath(file));
        OK(f.open(QIODevice::WriteOnly) && f.write("PS1='mine> '\n") > 0);
    }
    QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
    e.remove("ZDOTDIR");
    e.insert("HOME", home.path());
    e.insert("TERM", "xterm-256color");
    e.insert("BASH_SILENCE_DEPRECATION_WARNING", "1");
    Board             board(100, 24);
    Pty               pty;
    const QStringList command = Session::begin(program, SOURCE + "/qml/shell", e);
    pty.heard                 = [&](const char* data, size_t n) { board.screen.feed(data, n); };
    IS(pty.start(command, home.path(), e.toStringList(), 100, 24), "");
    const auto wait = [&](const std::function<bool()>& there) {
        return until([&] { pty.write(std::exchange(board.answers, {})); return there(); });
    };
    OK(wait([&] { return !board.screen.commands().empty() && board.all().contains("mine>"); }));
    pty.write("mkdir 'a;b%c #1' && cd 'a;b%c #1'\r");
    OK(wait([&] { return !board.folders.isEmpty() && board.folders.last().endsWith("/a;b%c #1"); }));
    QProcess ask;                         // PS0 came with 4.4: before that bash cannot tell when a command begins
    ask.start(program, {"-c", "echo $((BASH_VERSINFO[0] * 100 + BASH_VERSINFO[1]))"});
    ask.waitForFinished();
    if (name == "bash" && ask.readAllStandardOutput().trimmed().toInt() < 404)
        return void(std::cout << "bash: too old here to mark commands, only prompt and folder are tested" << std::endl);
    pty.write("sh -c 'echo \"x;y\"; exit 3'\r");
    OK(wait([&] { return !board.done.isEmpty() && board.done.last().exit == 3; }));
    if (!board.done.isEmpty()) {
        IS(board.done.last().text, "sh -c 'echo \"x;y\"; exit 3'");
        IS(Paper(board.screen).text(board.done.last().output, board.done.last().end), "x;y\n");
    }
    pty.write("exit\r");
    OK(wait([&] { return !pty.running(); }));
}

// ---- the command line, ssh, git -------------------------------------------------------------------------------
static Asked asked(std::vector<const char*> words) {
    words.insert(words.begin(), "dynos-quantum");
    return Asked::from(int(words.size()), const_cast<char**>(words.data()));
}

static void outside() {
    SAME(asked({"-e", "vim", "-e", "--drop"}).command, QStringList({"vim", "-e", "--drop"}));
    OK(!asked({"-e", "vim", "--drop"}).drop && asked({"--drop"}).drop);
    IS(asked({"--working-directory=/tmp"}).folder, "/tmp");
    IS(asked({"--working-directory", "/tmp", "--title", "a b", "--class", "x"}).title, "a b");
    OK(!asked({"-e"}).wrong.isEmpty() && !asked({"--title"}).wrong.isEmpty());
    SAME(asked({"--qml", "/x", "--check"}).rest, QStringList({"dynos-quantum", "--qml", "/x", "--check"}));

    QTemporaryDir folder;
    const auto    write = [&](const QString& name, const QByteArray& text) {
        QDir(folder.path()).mkpath(QFileInfo(name).path());
        QFile f(folder.filePath(name));
        OK(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
    };
    write("config", "Host lab  desk\n  HostName example.org\nhost=git\nHost *.example.org !not -oProxyCommand=x\nInclude more/*.conf config\n");
    write("more/a.conf", "Host inner lab\n");
    SAME(sshNames(folder.filePath("config")), QStringList({"lab", "desk", "git", "inner"}));
    SAME(sshNames(folder.filePath("none")), QStringList());

    write("work/.git/HEAD", "ref: refs/heads/feature/one\n");
    write("work/deep/file", "x");
    IS(branchOf(folder.filePath("work/deep")), "feature/one");
    write("work/.git/HEAD", "0123456789abcdef0123456789abcdef01234567\n");
    IS(branchOf(folder.filePath("work")).left(7), "0123456");

    const auto mine = processes(getsid(0)); // of this session, and of no other
    OK(std::any_of(mine.begin(), mine.end(), [](const Process& p) { return p.id == getpid() && !p.name.isEmpty() && p.memory > 0; }));
    OK(std::all_of(mine.begin(), mine.end(), [](const Process& p) { return p.session == getsid(0); }));

    Host host({}, {});
    IS(host.quoted({QUrl::fromLocalFile("/a b/it's")}), "'/a b/it'\\''s' ");
    IS(host.shortened(QDir::homePath() + "/x"), "~/x");
#ifndef Q_OS_MACOS
    IS(host.keys("⇧⌘D"), "Shift+Meta+D");
    IS(host.keys("⌃⇥"), "Ctrl+Tab");
#endif
}

// ---- boxes: a line that leaves a cell comes in at the next one at the same place -----------------------------
static QByteArray edge(char32_t rune, QSize size, Qt::Edge side) {
    QImage cell(size, QImage::Format_ARGB32_Premultiplied);
    cell.fill(0);
    drawBox(rune, cell);
    QByteArray  out;
    const bool  upright = side == Qt::LeftEdge || side == Qt::RightEdge;
    for (int i = 0; i < (upright ? size.height() : size.width()); ++i)
        out += char(qAlpha(upright ? cell.pixel(side == Qt::LeftEdge ? 0 : size.width() - 1, i) : cell.pixel(i, side == Qt::TopEdge ? 0 : size.height() - 1)));
    return out;
}

static void boxes() {
    const struct { const char32_t* runes; const char32_t* like; Qt::Edge side; } all[] = {
        {U"─┐┘┤┬┴┼╮╯", U"─", Qt::LeftEdge}, {U"─┌└├┬┴┼╭╰", U"─", Qt::RightEdge}, {U"│└┘├┤┴┼╰╯", U"│", Qt::TopEdge}, {U"│┌┐├┤┬┼╭╮", U"│", Qt::BottomEdge},
        {U"━┓┛┫┳┻╋", U"━", Qt::LeftEdge}, {U"┃┏┓┣┫┳╋", U"┃", Qt::BottomEdge}, {U"═╗╝╣╦╩╬", U"═", Qt::LeftEdge}, {U"║╔╗╠╣╦╬", U"║", Qt::BottomEdge},
        {U"█▀▌▛▙", U"█", Qt::LeftEdge}};
    for (const QSize size : {QSize(7, 15), QSize(8, 20), QSize(16, 37), QSize(17, 40), QSize(31, 70)})
        for (const auto& group : all) {
            if (group.like[0] == U'█') {
                SAME(edge(U'█', size, Qt::RightEdge), QByteArray(size.height(), char(255)));
                continue;
            }
            const QByteArray wanted = edge(group.like[0], size, group.side);
            OK(wanted.contains(char(255)));
            for (const char32_t* rune = group.runes; *rune; ++rune)
                SAME(edge(*rune, size, group.side), wanted);
        }
    for (const QSize size : {QSize(8, 20), QSize(17, 41)}) { // the eighths grow, and the last one is all
        int before = 0;
        for (char32_t rune = U'▁'; rune <= U'█'; ++rune) {
            const int filled = int(edge(rune, size, Qt::LeftEdge).count(char(255)));
            OK(filled > before);
            before = filled;
        }
        SAME(before, size.height());
    }
}

// The names of keys become signs, and no letter leaves its cell.
static void names() {
    const std::pair<std::u32string, std::u32string> all[] = {
        {U"Ctrl+C stops", U"    ⌃C stops"},           {U"Ctrl+Shift+P", U"         ⌃⇧P"},  {U"ctrl-z x", U"    ⌃z x"},
        {U"Ctrl alone", U" ⌃   alone"},               {U"Control+K", U"       ⌃K"},        {U"Control is a word", U"Control is a word"},
        {U"Alt+Ctrl+X", U"       ⌃⌥X"},               {U"Alt is a word", U"Alt is a word"}, {U"ctrl_key = 1", U"ctrl_key = 1"},
        {U"libctrl.so", U"libctrl.so"},               {U"Ctrl", U" ⌃  "},                  {U"|Ctrl+A|Ctrl+B|", U"|    ⌃A|    ⌃B|"},
        {U"shift-left", U"shift-left"},               {U"", U""},                          {U"Ctrl+", U" ⌃  +"},
    };
    for (const auto& [text, wanted] : all) {
        std::u32string seen = text;
        Page::name(seen);
        IS(QString::fromStdU32String(seen), QString::fromStdU32String(wanted));
        SAME(seen.size(), text.size());
    }
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    QGuiApplication app(argc, argv);
    QTimer          tick;                 // so that waiting for events ends
    tick.start(10);
    names();
    early();
    page();
    for (const char* name : {"zsh", "bash", "fish"})
        shell(name);
    outside();
    boxes();
    return result();
}
