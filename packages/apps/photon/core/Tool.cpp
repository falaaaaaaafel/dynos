#include "Tool.hpp"

#include <QFile>
#include <QStandardPaths>
#include <csignal>
#include <unistd.h>

QString Tool::path(const QString& program) { return program.startsWith('/') ? (QFile::exists(program) ? program : QString()) : QStandardPaths::findExecutable(program); }
QString Tool::missing(const QStringList& programs) {
    for (const auto& p : programs)
        if (path(p).isEmpty())
            return QStringLiteral("%1 is not installed.").arg(p.section('/', -1));
    return {};
}

Tool::Tool(QObject* parent) : QObject(parent) {
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, [this] { m_forced = true; tell(SIGKILL); });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { hear(QProcess::StandardOutput); });
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] { hear(QProcess::StandardError); });
    connect(&m_process, &QProcess::finished, this, &Tool::end);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) end(); });
}
Tool::~Tool() {
    if (running()) {
        m_process.disconnect(this);
        tell(SIGKILL);
        m_process.waitForFinished(1000);
    }
}

void Tool::start(const Call& call) {
    m_call = call;
    m_said.clear(), m_last.clear(), m_rest[0].clear(), m_rest[1].clear();
    m_stopped = m_forced = false;
    m_waits   = true;
    const auto program = path(call.program);
    if (program.isEmpty()) {
        m_last = missing({call.program}).toUtf8();
        QMetaObject::invokeMethod(this, &Tool::end, Qt::QueuedConnection);
        return;
    }
    m_process.setChildProcessModifier([front = call.front] {
        ::setsid();                                            // some start others: this way all of them can be stopped
        if (!front && ::nice(10) < 0) {}
    });
    auto around = QProcessEnvironment::systemEnvironment();
    around.insert("LC_ALL", "C.UTF-8");                        // names of any language, messages of one
    m_process.setProcessEnvironment(around);
    m_process.setWorkingDirectory(call.folder);
    m_process.setStandardInputFile(call.input.isEmpty() ? QProcess::nullDevice() : QString());
    m_process.start(program, call.arguments);
    if (!call.input.isEmpty())
        m_process.write(call.input), m_process.closeWriteChannel();
    m_group = m_process.processId();
}

void Tool::tell(int signal) {
    if (m_group > 0 && running() && ::kill(-pid_t(m_group), signal) != 0) // before setsid() there is no group yet
        ::kill(pid_t(m_group), signal);
}
void Tool::stop() {
    if (!running())
        return;
    m_stopped = true;
    tell(SIGCONT);
    tell(SIGKILL);
}
void Tool::finish(int patience) {
    if (!running() || m_patience.isActive())
        return;
    tell(SIGCONT);
    ::kill(pid_t(m_group), SIGINT);                            // to the program alone: a script tells its children itself
    m_patience.start(patience);
}
void Tool::pause(bool on) { tell(on ? SIGSTOP : SIGCONT); }

void Tool::hear(QProcess::ProcessChannel channel) {
    const bool error = channel == QProcess::StandardError;
    m_process.setReadChannel(channel);
    const auto more = m_process.readAll();
    if (!error && m_call.raw) {
        if (!more.isEmpty())
            emit data(more);
        return;
    }
    auto& rest = m_rest[error];
    rest += more;
    for (qsizetype end; (end = rest.indexOf('\n')) >= 0;) {
        const auto text = rest.left(end).trimmed();
        rest.remove(0, end + 1);
        if (!error && m_said.size() < 1 << 20)
            m_said += text + '\n';
        if (error && !text.isEmpty())
            m_last = text;
        emit line(text);
    }
    if (rest.size() > 1 << 20)                                 // no line is so long
        rest.clear();
}

void Tool::end() {
    if (!m_waits)
        return;
    m_waits = false;
    m_patience.stop();
    for (const auto channel : {QProcess::StandardOutput, QProcess::StandardError})
        if (m_process.isOpen())
            hear(channel);
    if (!m_rest[0].isEmpty() && !m_call.raw)
        m_said += m_rest[0], emit line(std::exchange(m_rest[0], {}));
    if (!m_rest[1].trimmed().isEmpty())
        m_last = std::exchange(m_rest[1], {}).trimmed();
    m_group = 0;
    const bool well = m_process.exitStatus() == QProcess::NormalExit && m_process.exitCode() == 0 && m_process.error() != QProcess::FailedToStart && !m_last.endsWith("is not installed.");
    emit done(well ? QString() : m_stopped ? QStringLiteral("Stopped.") : m_last.isEmpty() ? QStringLiteral("%1 failed without a word.").arg(m_call.program.section('/', -1)) : QString::fromUtf8(m_last).left(300));
}
