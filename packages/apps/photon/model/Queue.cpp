#include "Queue.hpp"
#include "Media.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStorageInfo>
#include <algorithm>
#include <cmath>

namespace {
    QSettings store() { return QSettings(QSettings::IniFormat, QSettings::UserScope, "dynos", "photon-speed"); }
    // A folder is moved as one; a file takes the place of the old one in a single step.
    bool place(const QString& from, const QString& to) {
        if (QFileInfo(from).isDir())
            return !QFileInfo::exists(to) && QDir().rename(from, to);
        return ::rename(QFile::encodeName(from).constData(), QFile::encodeName(to).constData()) == 0;
    }
}

Queue::Queue(QObject* parent) : QAbstractListModel(parent) {
    auto s = store();
    for (const auto& k : s.allKeys())
        m_speeds[k] = std::clamp(s.value(k).toDouble(), 0.05, 20.);
    connect(&m_tool, &Tool::line, this, [this](const QByteArray& line) {
        const double at = Bake::heard(line);
        const int    r  = row(m_now);
        if (at < 0 || r < 0)
            return;
        auto&       j    = m_jobs[r];
        const auto& step = j.plan.steps[j.step];
        double      all  = 0;
        for (const auto& s : j.plan.steps)
            all += s.weight;
        j.progress = std::clamp((m_done + step.weight * (step.length > 0 ? std::min(1., at / step.length) : 0)) / std::max(all, 1e-9), j.progress, 1.);
        const double gone = double(m_clock.elapsed()) - m_paused;
        if (j.progress > 0.02 && gone > 1500) {                // what is left takes as long as what is done did, for its share
            const double left = gone / j.progress * (1 - j.progress) / 1000;
            j.left            = j.left < 0 ? left : j.left + (left - j.left) * 0.2;
        }
        if (!m_said.isValid() || m_said.elapsed() > 150)
            m_said.restart(), tell(r);
    });
    connect(&m_tool, &Tool::done, this, [this](const QString& trouble) {
        const int r = row(m_now);
        if (r < 0)
            return;
        if (!trouble.isEmpty())
            return fail(trouble);
        m_done += m_jobs[r].plan.steps[m_jobs[r].step].weight;
        ++m_jobs[r].step;
        work();
    });
}
Queue::~Queue() = default;

QHash<int, QByteArray> Queue::roleNames() const { return {{Name, "name"}, {Says, "says"}, {State, "jobState"}, {Progress, "progress"}, {Left, "remaining"}, {Path, "path"}, {Trouble, "trouble"}, {Id, "jobId"}, {Size, "size"}}; }
QVariant Queue::data(const QModelIndex& index, int role) const {
    if (index.row() < 0 || index.row() >= m_jobs.size())
        return {};
    const auto& j = m_jobs[index.row()];
    switch (role) {
        case Name: return j.name;
        case Says: return j.says;
        case State: return j.state;
        case Progress: return j.progress;
        case Left: return j.left;
        case Path: return j.target;
        case Trouble: return j.trouble;
        case Id: return j.id;
        case Size: return double(j.bytes);
        default: return {};
    }
}
int Queue::row(int id) const {
    for (int i = 0; i < m_jobs.size(); ++i)
        if (m_jobs[i].id == id)
            return i;
    return -1;
}
void Queue::tell(int r) {
    emit dataChanged(index(r), index(r));
    emit changed();
}
int Queue::busy() const { return int(std::count_if(m_jobs.begin(), m_jobs.end(), [](const Job& j) { return j.state == "waiting" || j.state == "working" || j.state == "paused"; })); }
double Queue::progress() const {
    double done = 0, all = 0;
    for (const auto& j : m_jobs)
        if (j.state == "waiting" || j.state == "working" || j.state == "paused")
            all += std::max(1., j.plan.seconds), done += j.progress * std::max(1., j.plan.seconds);
    return all > 0 ? done / all : -1;
}

int Queue::put(const Plan& plan, const QString& target, const QString& name, const QString& kind, std::function<void(const QString&)> then) {
    beginInsertRows({}, int(m_jobs.size()), int(m_jobs.size()));
    Job j;
    j.id = ++m_ids, j.name = name, j.target = target, j.kind = kind, j.plan = plan, j.says = "Waiting", j.then = std::move(then);
    m_jobs << j;
    endInsertRows();
    emit changed();
    if (!m_now)
        next();
    return j.id;
}

void Queue::next() {
    m_now = 0;
    for (int r = 0; r < m_jobs.size(); ++r)
        if (m_jobs[r].state == "waiting") {
            auto& j = m_jobs[r];
            m_now   = j.id;
            j.state = "working";
            m_done = m_paused = 0;
            m_clock.start();
            const auto beside = QFileInfo(j.target).absolutePath();
            m_folder          = std::make_unique<QTemporaryDir>(beside + "/.photon-XXXXXX");
            if (!j.plan.trouble.isEmpty())
                return end(j.plan.trouble);
            if (!m_folder->isValid())
                return end(QFileInfo(beside).isDir() ? "Nothing may be written in this folder." : "This folder is not there.");
            if (const QStorageInfo disk(beside); disk.isValid() && double(disk.bytesAvailable()) < j.plan.bytes * 1.05)
                return end(QStringLiteral("There is not enough room: about %1 are needed, %2 are free.").arg(Media::size(j.plan.bytes), Media::size(double(disk.bytesAvailable()))));
            return work();
        }
}

void Queue::work() {
    const int r = row(m_now);
    if (r < 0)
        return;
    auto& j = m_jobs[r];
    while (j.step < j.plan.steps.size()) {
        const auto& step = j.plan.steps[j.step];
        if (!step.says.isEmpty())
            j.says = step.says;
        tell(r);
        if (step.call.program.isEmpty()) {
            if (const auto wrong = step.deed ? step.deed(m_folder->path()) : QString(); !wrong.isEmpty())
                return fail(wrong);
            m_done += step.weight;
            ++j.step;
            continue;
        }
        auto call   = step.call;
        call.folder = m_folder->path();
        return m_tool.start(call);
    }
    const auto made = m_folder->filePath(j.plan.result);
    if (QFileInfo(made).isDir() ? QDir(made).isEmpty() : QFileInfo(made).size() <= 0)
        return end("Nothing came out of it.");
    const double size = double(QFileInfo(made).size());
    if (j.plan.limit > 0 && size > j.plan.limit && !j.again) { // once more, with as much less as it was too much
        j.again = true;
        const double less = j.plan.limit / size * 0.97;
        for (auto& step : j.plan.steps)
            for (const auto* option : {"-b:v", "-maxrate", "-bufsize"})
                if (const auto at = step.call.arguments.indexOf(option); at >= 0)
                    if (auto& v = step.call.arguments[at + 1]; v.endsWith('k'))
                        v = QString::number(std::max(1, int(v.chopped(1).toDouble() * less))) + "k";
        for (auto& step : j.plan.steps)
            if (const auto at = step.call.arguments.indexOf("--size"); at >= 0)
                step.call.arguments[at + 1] = QString::number(step.call.arguments[at + 1].toDouble() * less, 'f', 2);
        j.step = 0, m_done = 0, j.says = "Once more, a little smaller";
        return work();
    }
    j.bytes = qint64(size);
    if (!place(made, j.target))
        return end("The finished file cannot be put in its place.");
    end({});
}

void Queue::fail(const QString& trouble) {
    const int r = row(m_now);
    if (r < 0 || trouble == "Stopped." || !m_jobs[r].plan.instead)
        return end(trouble);
    auto&      j    = m_jobs[r];
    const auto slow = j.plan.instead;                          // it holds the plan that is replaced
    j.plan = *slow, j.kind.clear();                            // what it takes says nothing about the way that was planned
    j.step = 0, j.left = -1, j.progress = 0, m_done = m_paused = 0;
    m_clock.start();
    for (const auto& name : QDir(m_folder->path()).entryList(QDir::Files))
        QFile::remove(m_folder->filePath(name));
    work();
}
void Queue::end(const QString& trouble) {
    const int r = row(m_now);
    m_folder.reset();
    if (r < 0)
        return next();
    auto& j   = m_jobs[r];
    j.state   = trouble.isEmpty() ? "done" : trouble == "Stopped." ? "stopped" : "failed";
    j.trouble = j.state == "failed" ? trouble : QString();
    j.says    = j.state == "done" ? "Finished" : j.state == "stopped" ? "Stopped" : trouble;
    j.left    = -1;
    if (j.state == "done") {
        j.progress = 1;
        const double took = (double(m_clock.elapsed()) - m_paused) / 1000 - 1, thought = j.plan.seconds - 1;
        if (!j.kind.isEmpty() && took > 3 && thought > 1 && !j.again) { // the next estimate is a better one
            m_speeds[j.kind] = std::clamp(speed(j.kind) * std::sqrt(thought / took), 0.05, 20.);
            store().setValue(j.kind, m_speeds[j.kind]);
        }
    }
    const auto then = j.then;
    const auto id = j.id;
    const auto path = j.target;
    tell(r);
    emit finished(id, path, trouble);
    if (then)
        then(trouble);
    next();
}

void Queue::pause(int id) {
    const int r = row(id);
    if (r < 0 || id != m_now)
        return;
    auto&             j  = m_jobs[r];
    const bool        on = j.state == "working";
    m_tool.pause(on);
    j.state = on ? "paused" : "working";
    m_paused += on ? -double(m_clock.elapsed()) : double(m_clock.elapsed());
    tell(r);
}
void Queue::stop(int id) {
    const int r = row(id);
    if (r < 0)
        return;
    if (id == m_now)
        return m_tool.running() ? m_tool.stop() : end("Stopped.");
    if (m_jobs[r].state == "waiting") {
        m_jobs[r].state = "stopped", m_jobs[r].says = "Stopped";
        return tell(r);
    }
    beginRemoveRows({}, r, r);
    m_jobs.removeAt(r);
    endRemoveRows();
    emit changed();
}
void Queue::clear() {
    for (int r = int(m_jobs.size()) - 1; r >= 0; --r)
        if (const auto& s = m_jobs[r].state; s == "done" || s == "failed" || s == "stopped")
            stop(m_jobs[r].id);
}
void Queue::stopAll() {
    for (auto& j : m_jobs)
        if (j.state == "waiting")
            j.state = "stopped", j.says = "Stopped";
    if (m_now)
        stop(m_now);
}

void Queue::check() {
    if (m_checks)
        return;
    m_checks = 3;
    const auto look = [this](const Call& call, std::function<void()> works) {
        auto* tool = new Tool(this);
        connect(tool, &Tool::done, this, [this, tool, works](const QString& trouble) {
            if (trouble.isEmpty())
                works();
            tool->deleteLater();
            if (--m_checks == 0)
                m_checks = -1;
            emit hardwareChanged();
        });
        tool->start(call);
    };
    for (const QString codec : {"h264", "hevc"})
        look(Bake::tryHardware(codec), [this, codec] { m_hardware << codec; });
    look(Bake::tryHardware("h264", true), [this] { m_frugal = true; });
}
