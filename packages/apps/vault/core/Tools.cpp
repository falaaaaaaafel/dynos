#include "Tools.hpp"

#include <QProcess>
#include <QStandardPaths>
#include <csignal>
#include <unistd.h>

Tools::Alias::Alias(const QString& path, const QString& ending) : m_path(m_dir.filePath("in." + ending)) {
    if (!m_dir.isValid() || ::symlink(path.toUtf8(), m_path.toUtf8()))
        throw Trouble{"There is no room for temporary files."};
}

QString Tools::path(const QString& tool) { return QStandardPaths::findExecutable(tool); }

QString Tools::missing(const QStringList& tools) {
    for (const auto& tool : tools)
        if (path(tool).isEmpty())
            return QStringLiteral("%1 is not installed.").arg(tool);
    return {};
}

QByteArray Tools::run(const Call& call, Watch& watch, const Line& line, qint64 most) {
    watch.pass();
    const auto program = path(call.tool);
    if (program.isEmpty())
        throw Trouble{missing({call.tool})};
    QProcess process;
    auto     around = QProcessEnvironment::systemEnvironment();
    around.insert("LC_ALL", "C.UTF-8");                        // names of any language, messages of one
    process.setProcessEnvironment(around);
    process.setChildProcessModifier([] {
        ::setsid();                                            // some start others: this way all of them can be stopped
        if (::nice(10) < 0) {}                                 // the desktop goes first
    });
    if (!call.into.isEmpty())
        process.setStandardOutputFile(call.into);
    process.start(program, call.arguments);
    if (!process.waitForStarted())
        throw Trouble{QStringLiteral("%1 does not start.").arg(call.tool)};
    const auto group = -pid_t(process.processId());
    process.write(call.input);
    process.closeWriteChannel();

    QByteArray said, wrong, rest[2];
    const auto hear = [&] {
        for (const bool error : {false, true}) {
            const auto more = error ? process.readAllStandardError() : process.readAllStandardOutput();
            auto&      kept = error ? wrong : said;
            kept += more.left(qMax<qint64>(0, most - kept.size()));
            if (!line)
                continue;
            auto& part = rest[error];
            part += more;
            for (qsizetype end; (end = part.indexOf('\n')) >= 0; part.remove(0, end + 1))
                line(part.left(end));
        }
    };
    bool resting = false;
    while (!process.waitForFinished(60) && process.state() != QProcess::NotRunning) {
        hear();
        if (watch.stopped) {
            ::kill(group, SIGKILL);
            process.waitForFinished();
            throw Stopped{};
        }
        if (watch.paused != resting) {
            resting = watch.paused;
            ::kill(group, resting ? SIGSTOP : SIGCONT);
        }
    }
    hear();
    if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0)
        return said;
    const auto lines = QString::fromUtf8(wrong).split('\n', Qt::SkipEmptyParts); // the last thing it said is the reason
    throw Trouble{QStringLiteral("%1: %2").arg(call.tool, lines.isEmpty() ? "It failed without a word." : lines.last().trimmed().left(300))};
}
