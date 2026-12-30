#include "Pty.hpp"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QStandardPaths>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <thread>
#include <unistd.h>
#ifdef Q_OS_MACOS
#include <sys/event.h>
#include <util.h>
#else
#include <pty.h>
#include <sys/syscall.h>
#endif

static constexpr int CHUNK  = 1 << 16;
static constexpr int BUDGET = 5;                   // milliseconds of reading, then the window gets its turn

QString Pty::start(const QStringList& command, const QString& folder, const QStringList& environment, int cols, int rows) {
    // After fork() a program with threads may only do very little, so all is made ready before.
    const QString program = command[0].contains('/') ? command[0] : QStandardPaths::findExecutable(command[0]);
    if (program.isEmpty() || !QFileInfo(program).isExecutable())
        return "There is no program “" + command[0] + "”.";
    std::vector<QByteArray> words, values;
    std::vector<char*>      argv, envp;
    for (const QString& w : command) words.push_back(w.toLocal8Bit());
    for (const QString& v : environment) values.push_back(v.toLocal8Bit());
    for (auto& w : words) argv.push_back(w.data());
    for (auto& v : values) envp.push_back(v.data());
    argv.push_back(nullptr);
    envp.push_back(nullptr);
    const QByteArray file = program.toLocal8Bit(), where = folder.toLocal8Bit(), home = qgetenv("HOME");

    winsize size{.ws_row = ushort(rows), .ws_col = ushort(cols), .ws_xpixel = 0, .ws_ypixel = 0};
    termios how{};
    how.c_iflag = ICRNL | IXON | IXANY | IMAXBEL | BRKINT | IUTF8;
    how.c_oflag = OPOST | ONLCR;
    how.c_cflag = CREAD | CS8 | HUPCL;
    how.c_lflag = ICANON | ISIG | IEXTEN | ECHO | ECHOE | ECHOK | ECHOKE | ECHOCTL;
    const std::pair<int, int> keys[] = {{VEOF, 4}, {VEOL, _POSIX_VDISABLE}, {VEOL2, _POSIX_VDISABLE}, {VERASE, 127}, {VWERASE, 23}, {VKILL, 21}, {VREPRINT, 18}, {VINTR, 3},
                                        {VQUIT, 28}, {VSUSP, 26}, {VSTART, 17}, {VSTOP, 19}, {VLNEXT, 22}, {VDISCARD, 15}, {VMIN, 1}, {VTIME, 0}};
    for (const auto& [key, value] : keys)
        how.c_cc[key] = cc_t(value);
    cfsetispeed(&how, B38400);
    cfsetospeed(&how, B38400);

    m_child = forkpty(&m_fd, nullptr, &how, &size);
    if (m_child < 0)
        return QString("No terminal: ") + strerror(errno);
    if (!m_child) {
        for (int s = 1; s < NSIG; ++s)
            signal(s, SIG_DFL);
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        if (where.isEmpty() || chdir(where.constData()))
            (void)!chdir(home.constData());
        execve(file.constData(), argv.data(), envp.data());
        _exit(127);
    }
    fcntl(m_fd, F_SETFD, FD_CLOEXEC);
    fcntl(m_fd, F_SETFL, fcntl(m_fd, F_GETFL) | O_NONBLOCK);
    m_in = std::make_unique<QSocketNotifier>(m_fd, QSocketNotifier::Read);
    connect(m_in.get(), &QSocketNotifier::activated, this, &Pty::read);
    m_out = std::make_unique<QSocketNotifier>(m_fd, QSocketNotifier::Write);
    m_out->setEnabled(false);
    connect(m_out.get(), &QSocketNotifier::activated, this, &Pty::drain);
    watch();
    return {};
}

// A program that the shell left behind may keep the terminal open, so the end of the shell itself is what counts.
void Pty::watch() {
#ifdef Q_OS_MACOS
    m_end = kqueue();
    struct kevent wanted;
    EV_SET(&wanted, m_child, EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT, 0, nullptr);
    if (kevent(m_end, &wanted, 1, nullptr, 0, nullptr) < 0) // it was faster
        return QMetaObject::invokeMethod(this, &Pty::reap, Qt::QueuedConnection), void();
#else
    m_end = int(syscall(SYS_pidfd_open, m_child, 0));
#endif
    fcntl(m_end, F_SETFD, FD_CLOEXEC);
    m_over = std::make_unique<QSocketNotifier>(m_end, QSocketNotifier::Read);
    connect(m_over.get(), &QSocketNotifier::activated, this, &Pty::reap);
}

void Pty::read() {
    static char   buffer[CHUNK];
    QElapsedTimer clock;
    clock.start();
    do {
        const ssize_t n = ::read(m_fd, buffer, sizeof buffer);
        if (n <= 0) {
            if (n == 0 || (errno != EAGAIN && errno != EINTR)) // Linux says EIO when nobody has it open any more
                m_in->setEnabled(false);
            return;
        }
        heard(buffer, size_t(n));
    } while (m_fd >= 0 && clock.elapsed() < BUDGET);
}

void Pty::write(const QByteArray& bytes) {
    if (m_fd < 0 || bytes.isEmpty())
        return;
    m_unsent += bytes;
    drain();
}

void Pty::drain() {
    while (!m_unsent.isEmpty()) {
        const ssize_t n = ::write(m_fd, m_unsent.constData(), size_t(m_unsent.size()));
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && errno != EAGAIN)
            m_unsent.clear();
        if (n <= 0)
            break;
        m_unsent.remove(0, n);
    }
    m_out->setEnabled(!m_unsent.isEmpty());
}

void Pty::resize(int cols, int rows, int width, int height) {
    const winsize size{.ws_row = ushort(rows), .ws_col = ushort(cols), .ws_xpixel = ushort(width), .ws_ypixel = ushort(height)};
    if (m_fd >= 0)
        ioctl(m_fd, TIOCSWINSZ, &size);
}

pid_t Pty::foreground() const { return m_fd < 0 ? -1 : tcgetpgrp(m_fd); }

void Pty::hangUp() {
    if (m_child > 0)
        ::kill(-m_child, SIGHUP);
}

void Pty::reap() {
    int         status = 0;
    const pid_t child  = m_child;
    if (child <= 0 || waitpid(child, &status, 0) != child)
        return;
    m_over.reset();
    for (QElapsedTimer clock = [] { QElapsedTimer c; c.start(); return c; }(); m_in->isEnabled() && clock.elapsed() < 200;) {
        pollfd wait{m_fd, POLLIN, 0};            // its last words
        if (poll(&wait, 1, 0) <= 0)
            break;
        read();
    }
    m_child = -1;
    m_in.reset();
    m_out.reset();
    ::close(m_fd);
    ::close(m_end);
    m_fd = m_end = -1;
    emit ended(WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status));
}

Pty::~Pty() {
    if (m_child <= 0)
        return;
    m_in.reset();
    m_out.reset();
    m_over.reset();
    hangUp();
    ::close(m_fd);
    ::close(m_end);
    // It gets a moment to say goodbye, without anyone waiting for it.
    if (waitpid(m_child, nullptr, WNOHANG) == 0)
        std::thread([child = m_child] {
            for (int i = 0; i < 20; ++i) {
                usleep(100000);
                if (waitpid(child, nullptr, WNOHANG) != 0)
                    return;
            }
            ::kill(-child, SIGKILL);
            waitpid(child, nullptr, 0);
        }).detach();
}
