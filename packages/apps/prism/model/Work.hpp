// One thing that takes a while: it runs beside the window, says how far it is, and can be stopped.
#pragma once
#include "core/Safe.hpp"

#include <QObject>
#include <QPointer>
#include <QVariant>
#include <atomic>
#include <functional>
#include <memory>

class QThreadPool;

class Work : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY progressed)

  public:
    struct Watch {
        std::atomic<bool>   stopped = false;
        std::atomic<double> done    = 0;
        std::function<bool()>       stop() const { return [this] { return stopped.load(); }; }
        std::function<void(double)> tell() { return [this](double d) { done = d; }; }
        void                        check() const { if (stopped) throw Trouble(QString()); }
    };
    explicit Work(QObject* parent = nullptr) : QObject(parent) {}
    ~Work() override;
    bool    running() const { return m_watch != nullptr; }
    QString title() const { return m_title; }
    double  progress() const { return m_watch ? m_watch->done.load() : 0; }
    // `work` runs in a thread and may throw Trouble; then one of the others is called here. Only one at a time: false if one is running.
    bool start(const QString& title, std::function<QVariant(Watch&)> work, std::function<void(const QVariant&)> done, std::function<void(const QString&)> failed = {});
    Q_INVOKABLE void stop();

  signals:
    void changed();
    void progressed();

  private:
    void timerEvent(QTimerEvent*) override;
    std::shared_ptr<Watch> m_watch;
    QString                m_title;
    int                    m_timer = 0;
};
