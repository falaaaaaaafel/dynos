// How a running operation and the rest of the app talk: progress one way, pause, stop and answers the other way.
#pragma once
#include <QMutex>
#include <QString>
#include <QThread>
#include <atomic>
#include <functional>

struct Trouble {                                               // thrown: why a file could not be handled, for the user
    QString what;
    int     code = 0;                                          // errno, where there is one
    bool    final = false;                                     // the next file would not fare better: the disk is full
};
struct Stopped {};                                             // thrown: the user has had enough

struct Clash {                                                 // something of this name is already there
    QString from, to;
    bool    fromFolder = false, toFolder = false;
};
enum class Answer { Replace, KeepBoth, Skip, Merge, Stop };
struct Reply {
    Answer answer = Answer::Stop;
    bool   forAll = false;
};

struct Watch {
    std::atomic<qint64> done{0}, total{0};                     // bytes, or steps where there are no bytes
    std::atomic<int>    items{0}, count{0};
    std::atomic<bool>   paused{false}, stopped{false};
    std::function<Reply(const Clash&)>   ask  = [](const Clash&) { return Reply{}; };
    std::function<void(const Trouble&)>  tell = [](const Trouble&) {}; // one file went wrong, the others go on

    void pass() const {                                        // called often: here it waits, and here it ends
        while (paused && !stopped)
            QThread::msleep(40);
        if (stopped)
            throw Stopped{};
    }
    void at(const QString& name) {
        QMutexLocker lock(&m_mutex);
        m_now = name;
    }
    QString now() {
        QMutexLocker lock(&m_mutex);
        return m_now;
    }

  private:
    QMutex  m_mutex;
    QString m_now;
};
