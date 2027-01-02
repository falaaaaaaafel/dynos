#include "Session.hpp"
#include "Paper.hpp"
#include "Probe.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSysInfo>
#include <pwd.h>
#include <unistd.h>

// What the screen hears goes on to those who look at the session.
struct Session::Ears : ScreenEars {
    explicit Ears(Session& session) : s(session) {}
    Session& s;
    void answer(const QByteArray& bytes) override {
        if (s.m_pty.unsent() < 1 << 20)    // one that only asks and never listens gets no more answers
            s.m_pty.write(bytes);
    }
    void titled(const QString& title) override {
        // Many shells call themselves user@computer:folder at every prompt. Here that is known, and the folder says more.
        static const passwd* user = getpwuid(getuid());
        static const QString self = QString::fromLocal8Bit(user ? user->pw_name : "") + '@' + QSysInfo::machineHostName().section('.', 0, 0);
        s.m_title = title.startsWith(self) ? QString() : title.trimmed();
        emit s.changed();
    }
    void rang() override { emit s.rang(); }
    void copied(const QByteArray& text) override { emit s.clipboardWanted(QString::fromUtf8(text)); }
    void announced(const QString& title, const QString& body) override { emit s.announced(title, body); }
    void went(const QString& host, const QString& folder) override {
        const auto name = [](const QString& h) { return h.section('.', 0, 0).toLower(); };
        const bool here = host.isEmpty() || host == "localhost" || name(host) == name(QSysInfo::machineHostName());
        s.m_told        = true;
        s.m_host        = here ? QString() : host;
        s.m_folder      = folder;
        if (here)
            s.m_here = folder;
        s.m_branch = here ? branchOf(folder) : QString();
        emit s.changed();
    }
    void began(Command& command) override {
        if (command.text.isEmpty())        // the shell did not say, but it stands there
            command.text = Paper(s.m_screen).text(command.typed, command.output).trimmed();
        s.m_program = command.text.section(' ', 0, 0).section('/', -1);
        emit s.changed();
    }
    void ended(const Command& command) override {
        s.m_program.clear();
        s.m_branch = s.m_host.isEmpty() ? branchOf(s.m_folder) : QString();
        emit s.changed();
        emit s.finished(command.text, command.exit, double(command.ended - command.began) / 1000);
    }
};

Session::Session(QStringList command, QString folder, QString scripts, QObject* parent)
    : QObject(parent), m_command(std::move(command)), m_folder(folder.isEmpty() || !QFileInfo(folder).isDir() ? QDir::homePath() : folder), m_here(m_folder),
      m_scripts(std::move(scripts)), m_ears(std::make_unique<Ears>(*this)), m_screen(*m_ears, 80, 24) {
    m_pty.heard = [this](const char* data, size_t size) {
        m_screen.feed(data, size);
        emit output();
    };
    connect(&m_pty, &Pty::ended, this, [this](int status) {
        m_status = status;
        m_program.clear();
        m_look.stop();
        emit changed();
        emit ended();
    });
    m_look.setInterval(1000);
    connect(&m_look, &QTimer::timeout, this, &Session::look);
}

Session::~Session() = default;

QStringList Session::begin(const QString& shell, const QString& scripts, QProcessEnvironment& e) {
    const QString name = QFileInfo(shell).fileName();
    if (name == "bash" && QFile::exists(scripts + "/quantum.bash"))
        return {shell, "--rcfile", scripts + "/quantum.bash"};
    if (name == "zsh" && QFile::exists(scripts + "/zsh/.zshenv")) {
        e.insert("QUANTUM_ZDOTDIR", e.value("ZDOTDIR"));
        e.insert("QUANTUM_SHELL", scripts + "/quantum.zsh");
        e.insert("ZDOTDIR", scripts + "/zsh");
    } else if (name == "fish") {
        const QString old = e.value("XDG_DATA_DIRS");
        e.insert("QUANTUM_DATA_DIRS", old);
        e.insert("XDG_DATA_DIRS", scripts + ':' + (old.isEmpty() ? QString("/usr/local/share:/usr/share") : old));
    }
    return {shell, "-l"};
}

QStringList Session::environment(QStringList& command) const {
    QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
    for (const char* mine : {"QT_WAYLAND_DISABLE_WINDOWDECORATION", "LINES", "COLUMNS", "XDG_ACTIVATION_TOKEN", "DESKTOP_STARTUP_ID", "TERMINFO", "TERM_SESSION_ID", "TERM_PROGRAM_VERSION", "QUANTUM_GREETS"})
        e.remove(mine);
    e.insert("TERM", "xterm-256color");
    e.insert("COLORTERM", "truecolor");
    e.insert("TERM_PROGRAM", "Quantum");
    if (command.isEmpty()) {
        const passwd* user  = getpwuid(getuid());
        QString       shell = e.value("SHELL", user ? QString::fromLocal8Bit(user->pw_shell) : QString());
        if (!QFileInfo(shell).isExecutable())
            shell = "/bin/sh";
        e.insert("SHELL", shell);
        command = begin(shell, m_scripts, e);
        if (m_greets)
            e.insert("QUANTUM_GREETS", "1");
    }
    return e.toStringList();
}

void Session::resize(int cols, int rows, int width, int height) {
    if (m_begun && cols == m_screen.cols() && rows == m_screen.rows())
        return;
    m_screen.resize(cols, rows);
    if (std::exchange(m_begun, true))
        return m_pty.resize(cols, rows, width, height);
    QStringList       command = m_command;
    const QStringList with    = environment(command);
    m_shell                   = QFileInfo(command.value(0)).fileName();
    m_failure                 = m_pty.start(command, m_folder, with, cols, rows);
    m_branch                  = branchOf(m_folder);
    if (m_watched && m_failure.isEmpty())
        m_look.start();
    emit changed();
    if (!m_failure.isEmpty())
        emit ended();
}

QString Session::title() const {
    if (!m_name.isEmpty())
        return m_name;
    if (!m_title.isEmpty())
        return m_title;
    if (!m_program.isEmpty())
        return m_program;
    if (!m_command.isEmpty())
        return QFileInfo(m_command[0]).fileName();
    return place();
}

QString Session::place() const {
    const QString folder = m_folder == QDir::homePath() ? "Home" : m_folder == "/" ? "/" : QFileInfo(m_folder).fileName();
    return m_host.isEmpty() ? folder : m_host + ": " + folder;
}

void Session::rename(const QString& name) {
    m_name = name.trimmed();
    emit changed();
}

void Session::clear() {
    m_screen.clear();
    emit output();
}

bool Session::busy() const {
    return m_pty.running() && (!m_command.isEmpty() || m_pty.foreground() != m_pty.child());
}

QVariantList Session::commands() const {
    QVariantList out;
    const auto&  all = m_screen.commands();
    for (auto c = all.rbegin(); c != all.rend(); ++c)
        if (c->ran() && !c->text.isEmpty())
            out << QVariantMap{{"text", c->text}, {"exit", c->exit}, {"done", c->done()}, {"began", c->began}, {"line", c->prompt.line},
                               {"seconds", double((c->done() ? c->ended : QDateTime::currentMSecsSinceEpoch()) - c->began) / 1000}};
    return out;
}

void Session::setWatched(bool on) {
    if (on == m_watched)
        return;
    m_watched = on;
    m_seconds = -1;
    on && m_pty.running() ? m_look.start() : m_look.stop();
    if (m_look.isActive())
        look();
    emit changed();
}

void Session::look() {
    const auto   all = processes(m_pty.child());
    const pid_t  front = m_pty.foreground();
    double       seconds = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_memory         = 0;
    QString program;
    for (const Process& p : all) {
        seconds += p.seconds;
        m_memory += double(p.memory);
        if (p.id == front && front != m_pty.child())
            program = p.name;
    }
    m_load    = m_seconds < 0 || now <= m_asked ? 0 : std::max(0.0, (seconds - m_seconds) * 1000 / double(now - m_asked));
    m_seconds = seconds;
    m_asked   = now;
    if (!program.isEmpty() || front == m_pty.child())
        m_program = program;
    if (!m_told)
        if (const QString folder = folderOf(front > 0 ? front : m_pty.child()); !folder.isEmpty() && folder != m_folder) {
            m_folder = m_here = folder;
            m_branch          = branchOf(folder);
        }
    emit changed();
}
