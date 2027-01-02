#include "Queue.hpp"
#include "Entry.hpp"

#include <QCoreApplication>
#include <QDataStream>
#include <QFileInfo>
#include <QMutex>
#include <QSaveFile>
#include <QWaitCondition>
#include <cmath>

namespace {
    struct Words { Order::Verb verb; const char *id, *doing, *done; };
    constexpr Words WORDS[] = {
        {Order::Copy, "copy", "Copying", "Copy"}, {Order::Move, "move", "Moving", "Move"}, {Order::Duplicate, "duplicate", "Duplicating", "Duplicate"}, {Order::Link, "link", "Linking", "Link"},
        {Order::NewFolder, "folder", "Making", "New Folder"}, {Order::NewFile, "file", "Making", "New File"}, {Order::Rename, "rename", "Renaming", "Rename"}, {Order::Trash, "trash", "Moving to the Trash:", "Move to Trash"},
        {Order::Restore, "restore", "Putting back", "Put Back"}, {Order::Delete, "delete", "Deleting", "Delete"}, {Order::EmptyTrash, "empty", "Emptying the Trash", "Empty Trash"}, {Order::Compress, "compress", "Compressing", "Compress"},
        {Order::Extract, "extract", "Extracting", "Extract"}, {Order::Convert, "convert", "Converting", "Convert"}, {Order::Tag, "tag", "Tagging", "Change of Tags"}, {Order::Allow, "allow", "Changing", "Change of Permissions"},
        {Order::Tidy, "tidy", "Tidying", "Tidying"}, {Order::Untidy, "untidy", "Putting back the Downloads", "Putting Back"},
    };
    const Words* words(Order::Verb verb) {
        for (const auto& w : WORDS)
            if (w.verb == verb)
                return &w;
        return nullptr;
    }
    QString name(const QString& path) { return "“" + (path == "/" ? path : path.mid(path.lastIndexOf('/') + 1)) + "”"; }
    QString things(const Order& o) {
        if (o.what.size() == 1)
            return name(o.what.first());
        return o.what.isEmpty() ? (o.names.isEmpty() ? QString() : name(o.names.first())) : Say::count(o.what.size(), "item");
    }
    QString left(double seconds) {
        if (seconds < 60)
            return seconds < 5 ? "a few seconds left" : QStringLiteral("about %1 seconds left").arg(int(std::ceil(seconds / 5) * 5));
        const auto minutes = std::lround(seconds / 60);
        return minutes < 60 ? "about " + Say::count(minutes, "minute") + " left" : "about " + Say::count(std::lround(seconds / 3600), "hour") + " left";
    }
}

struct Job::Asking {
    QMutex         mutex;
    QWaitCondition ready;
    bool           answered = false;
    Reply          reply;
};

Job::Job(const Order& order, QObject* parent) : QObject(parent), m_order(order), m_watch(std::make_shared<Watch>()), m_asking(std::make_shared<Asking>()) {
    const auto* w = words(order.verb);
    m_title       = w ? QString(w->doing) + (order.verb == Order::EmptyTrash ? QString() : ' ' + things(order)) : order.title;
    if (order.verb == Order::Copy || order.verb == Order::Move)
        m_title += " to " + name(order.into);
    m_detail = "Waiting";
}

void Job::run(QThreadPool& pool) {
    // The queue waits for its threads before it goes, so `this` is there as long as they are.
    m_watch->ask = [this, asking = m_asking, watch = m_watch.get()](const Clash& clash) {
        QMutexLocker lock(&asking->mutex);
        asking->answered = false;
        QMetaObject::invokeMethod(this, [this, clash] { ask(clash); }, Qt::QueuedConnection);
        while (!asking->answered && !watch->stopped)
            asking->ready.wait(&asking->mutex, 200);
        return asking->answered ? asking->reply : Reply{};
    };
    pool.start([this, order = m_order, watch = m_watch] {
        QMetaObject::invokeMethod(this, [this] { m_running = true; m_clock.start(); emit changed(); }, Qt::QueuedConnection);
        const auto outcome = carryOut(order, *watch);
        QMetaObject::invokeMethod(this, [this, outcome] {
            m_outcome  = outcome;
            m_troubles = outcome.troubles;
            m_running  = false;
            m_over     = true;
            m_question.clear();
            emit changed();
        }, Qt::QueuedConnection);
    });
}

void Job::ask(const Clash& clash) {
    const auto from = Entries::of(clash.from), to = Entries::of(clash.to);
    if (!from || !to)
        return answer("skip", false);                          // one of them is gone: there is nothing left to ask
    m_question = {{"name", to->name}, {"into", name(QFileInfo(clash.to).path())}, {"folders", clash.fromFolder && clash.toFolder}, {"from", from->map()}, {"to", to->map()}, {"newer", from->modified > to->modified}, {"more", m_order.what.size() > 1 || clash.from != m_order.what.value(0)}};
    emit changed();
    emit static_cast<Queue*>(parent())->asking(this);
}
void Job::answer(const QString& what, bool forAll) {
    QMutexLocker lock(&m_asking->mutex);
    const QMap<QString, Answer> all{{"replace", Answer::Replace}, {"both", Answer::KeepBoth}, {"skip", Answer::Skip}, {"merge", Answer::Merge}};
    m_asking->reply    = {all.value(what, Answer::Stop), forAll};
    m_asking->answered = true;
    m_asking->ready.wakeAll();
    lock.unlock();
    m_question.clear();
    emit changed();
}
void Job::pause(bool on) {
    m_watch->paused = m_paused = on;
    m_speed = 0;
    m_clock.restart();
    m_last = m_watch->done;
    emit changed();
}
void Job::stop() {
    m_watch->stopped = true;
    answer("stop", false);
}

// Ten times a second: how far it is, how fast, and how long it will take. The speed is an average that forgets with a
// time constant of three seconds, so one slow file does not make the numbers jump.
void Job::tick() {
    if (!m_running)
        return;
    const qint64 done = m_watch->done, total = m_watch->total;
    const int    items = m_watch->items, count = m_watch->count;
    m_fraction = total > 0 ? qBound(0.0, double(done) / total, 1.0) : count > 1 ? qBound(0.0, double(items) / count, 1.0) : -1;
    const bool bytes = total > 0 && m_order.verb != Order::Convert;
    if (const double dt = m_clock.restart() / 1000.0; dt > 0 && !m_paused) {
        const double now = (done - m_last) / dt, weight = m_speed > 0 ? 1 - std::exp(-dt / 3) : 1;
        m_speed += (now - m_speed) * weight;
    }
    m_last = done;
    QStringList parts;
    if (m_paused)
        parts << "Paused";
    if (bytes)
        parts << Say::size(qMin(done, total)) + " of " + Say::size(total);
    else if (count > 1)
        parts << QStringLiteral("%1 of %2").arg(qMin(items + 1, count)).arg(count);
    if (bytes && !m_paused && m_speed > 1000)
        parts << Say::size(qint64(m_speed)) + "/s";
    if (total > 0 && !m_paused && m_speed > 0 && done < total && done > 0)
        parts << left((total - done) / m_speed);
    m_detail = parts.isEmpty() ? m_watch->now() : parts.join(", ");
    emit changed();
}

Queue::Queue(QObject* parent) : QObject(parent) {
    m_slow.setMaxThreadCount(1);
    m_fast.setMaxThreadCount(1);
    m_tick.setInterval(100);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        for (auto* job : std::as_const(m_jobs))
            static_cast<Job*>(job)->tick();
        emit progress();
    });
}
Queue::~Queue() {                                              // what is half done is cleared away before we go
    for (auto* job : std::as_const(m_jobs))
        static_cast<Job*>(job)->stop();
    m_slow.waitForDone();
    m_fast.waitForDone();
}

Job* Queue::start(const QString& verb, const QStringList& what, const QString& into, const QStringList& names, const QVariantMap& how) {
    for (const auto& w : WORDS)
        if (verb == w.id)
            return start(Order{w.verb, what, into, names, how, {}, {}});
    qWarning("Queue: nobody knows how to %s", qPrintable(verb));
    return nullptr;
}
Job* Queue::start(const Order& order, bool again) {
    auto* job = new Job(order, this);
    m_jobs << job;
    connect(job, &Job::changed, this, [this, job, again] { if (job->m_over && m_jobs.contains(job)) over(job, again); });
    job->run(order.quick() ? m_fast : m_slow);
    m_tick.start();
    emit changed();
    return job;
}
void Queue::reverse(QList<Deed>& stack, bool again) {
    if (stack.isEmpty())
        return;
    const auto deed = stack.takeLast();
    start(Order{Order::Reverse, {}, {}, {}, {}, deed.steps, deed.title}, again);
    emit undoChanged();
}

void Queue::over(Job* job, bool again) {
    const auto& order = job->m_order;
    const auto& out   = job->m_outcome;
    m_jobs.removeOne(job);
    if (!busy())
        m_tick.stop();
    if (!out.steps.isEmpty()) {
        const auto* w     = words(order.verb);
        const auto  title = w ? w->done + (order.verb == Order::NewFolder || order.verb == Order::NewFile || order.what.isEmpty() ? QString() : " of " + things(order)) : order.title;
        const bool  back  = order.verb == Order::Reverse && !again;
        auto&       stack = back ? m_redo : m_undo;
        stack << Deed{title, out.steps};
        if (stack.size() > 100)
            stack.removeFirst();
        if (order.verb != Order::Reverse)                      // after something new there is nothing to redo
            m_redo.clear();
        emit undoChanged();
    }
    const auto* w = words(order.verb);
    emit changed();
    emit progress();
    emit finished(out.made, order.into, w ? w->id : again ? "redo" : "undo");
    if (!out.troubles.isEmpty())
        emit troubled(out.troubles);
    job->deleteLater();
}
constexpr quint32 DEEDS = 0x64794f31;                          // what the file begins with
void Queue::keepIn(const QString& path) {
    m_file = path;
    connect(qApp, &QCoreApplication::aboutToQuit, this, &Queue::write);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_5);
    quint32 kind = 0;
    in >> kind;
    QList<Deed> read[2];
    for (auto& stack : read) {
        quint32 deeds = 0;
        in >> deeds;
        for (quint32 i = 0; i < deeds && in.status() == QDataStream::Ok; ++i) {
            Deed    deed;
            quint32 steps = 0;
            in >> deed.title >> steps;
            for (quint32 k = 0; k < steps && in.status() == QDataStream::Ok; ++k) {
                Step   step{};
                qint32 what = 0;
                in >> what >> step.a >> step.b >> step.before >> step.after;
                step.kind = Step::Kind(what);
                deed.steps << step;
            }
            stack << deed;
        }
    }
    file.close();
    QFile::remove(path);                                       // each deed is undone once
    if (kind != DEEDS || in.status() != QDataStream::Ok)       // half a file is no file
        return;
    m_undo = read[0];
    m_redo = read[1];
    emit undoChanged();
}
void Queue::write() const {
    qsizetype steps = 0;
    QList<Deed> last[2];
    const QList<Deed>* all[2] = {&m_undo, &m_redo};
    for (int i = 0; i < 2; ++i)                                // the newest of each, as long as it stays a small file
        for (auto it = all[i]->rbegin(); it != all[i]->rend() && last[i].size() < 20 && (steps += it->steps.size()) <= 20000; ++it)
            last[i].prepend(*it);
    if (m_file.isEmpty() || (last[0].isEmpty() && last[1].isEmpty()))
        return;
    QSaveFile file(m_file);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_5);
    out << DEEDS;
    for (const auto& stack : last) {
        out << quint32(stack.size());
        for (const auto& deed : stack) {
            out << deed.title << quint32(deed.steps.size());
            for (const auto& s : deed.steps)
                out << qint32(s.kind) << s.a << s.b << s.before << s.after;
        }
    }
    file.commit();
}
bool Queue::busy() const { return std::any_of(m_jobs.begin(), m_jobs.end(), [](auto* job) { return !static_cast<Job*>(job)->m_over; }); }
double Queue::fraction() const {
    double all = 0;
    int    n   = 0;
    for (auto* job : m_jobs)
        if (const auto f = static_cast<Job*>(job)->m_fraction; f >= 0) {
            all += f;
            ++n;
        }
    return n ? all / n : -1;
}
