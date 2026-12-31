#include "Work.hpp"

#include <QCoreApplication>
#include <QThreadPool>
#include <QTimerEvent>

Work::~Work() {
    if (m_watch)
        m_watch->stopped = true;                               // the thread holds its own share of it and ends by itself
}
bool Work::start(const QString& title, std::function<QVariant(Watch&)> work, std::function<void(const QVariant&)> done, std::function<void(const QString&)> failed) {
    if (m_watch)
        return false;
    m_watch = std::make_shared<Watch>();
    m_title = title;
    m_timer = startTimer(80);
    emit changed();
    const QPointer<Work> self(this);
    QThreadPool::globalInstance()->start([self, watch = m_watch, work = std::move(work), done = std::move(done), failed = std::move(failed)] {
        QVariant result;
        QString  trouble;
        bool     good = false;
        try {
            result = work(*watch);
            good   = !watch->stopped;
        } catch (const Trouble& t) {
            trouble = t.text;
        } catch (const std::exception& e) {
            trouble = QString::fromLocal8Bit(e.what());
        }
        QMetaObject::invokeMethod(qApp, [=] {
            if (!self || self->m_watch != watch)
                return;
            self->killTimer(self->m_timer);
            self->m_watch.reset();
            emit self->changed();
            if (good && done)
                done(result);
            else if (!good && failed)
                failed(watch->stopped ? QString() : trouble);
        });
    });
    return true;
}
void Work::stop() {
    if (m_watch)
        m_watch->stopped = true;
}
void Work::timerEvent(QTimerEvent*) { emit progressed(); }
