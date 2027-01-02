// All that is being done with files, and what can be undone. Long things wait for each other, for two copies at once are
// slower than one after the other; what takes no time is done in between.
#pragma once
#include "../core/Order.hpp"
#include <QElapsedTimer>
#include <QObject>
#include <QThreadPool>
#include <QTimer>
#include <memory>

class Job : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title MEMBER m_title CONSTANT)          // "Copying 3 items to “Documents”"
    Q_PROPERTY(QString detail MEMBER m_detail NOTIFY changed)  // "1.2 GB of 4 GB, 120 MB/s, about 2 minutes left"
    Q_PROPERTY(double fraction MEMBER m_fraction NOTIFY changed) // 0..1; -1: nobody knows
    Q_PROPERTY(bool paused MEMBER m_paused NOTIFY changed)
    Q_PROPERTY(bool running MEMBER m_running NOTIFY changed)   // else it waits, or is over
    Q_PROPERTY(bool over MEMBER m_over NOTIFY changed)
    Q_PROPERTY(bool quick READ quick CONSTANT)
    Q_PROPERTY(QStringList troubles MEMBER m_troubles NOTIFY changed)
    Q_PROPERTY(QVariantMap question MEMBER m_question NOTIFY changed) // { name, into, folders, times, sizes }; empty: none

  public:
    Job(const Order& order, QObject* parent);
    Q_INVOKABLE void pause(bool on);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void answer(const QString& what, bool forAll); // replace both skip merge stop
    bool             quick() const { return m_order.quick(); }

  signals:
    void changed();

  private:
    friend class Queue;
    struct Asking;                                             // where the thread waits for the answer
    void run(QThreadPool& pool);
    void tick();
    void ask(const Clash& clash);

    Order                   m_order;
    Outcome                 m_outcome;
    std::shared_ptr<Watch>  m_watch;
    std::shared_ptr<Asking> m_asking;
    QString                 m_title, m_detail;
    double                  m_fraction = 0, m_speed = 0;
    bool                    m_paused = false, m_running = false, m_over = false;
    QStringList             m_troubles;
    QVariantMap             m_question;
    QElapsedTimer           m_clock;
    qint64                  m_last = 0;
};

class Queue : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<QObject*> jobs READ jobs NOTIFY changed)  // those that run or wait
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(double fraction READ fraction NOTIFY progress)  // of all together
    Q_PROPERTY(QString undoText READ undoText NOTIFY undoChanged) // "Copy of 3 items"; empty: nothing to undo
    Q_PROPERTY(QString redoText READ redoText NOTIFY undoChanged)

  public:
    explicit Queue(QObject* parent = nullptr);
    ~Queue() override;
    // verb: copy move duplicate link folder file rename trash restore delete empty compress extract convert tag allow tidy untidy
    Q_INVOKABLE Job* start(const QString& verb, const QStringList& what, const QString& into = {}, const QStringList& names = {}, const QVariantMap& how = {});
    Q_INVOKABLE void undo() { reverse(m_undo, false); }
    Q_INVOKABLE void redo() { reverse(m_redo, true); }
    QList<QObject*>  jobs() const { return m_jobs; }
    bool             busy() const;
    double           fraction() const;
    QString          undoText() const { return m_undo.isEmpty() ? QString() : m_undo.last().title; }
    // Vault ends when nothing is left to do, but Undo is for all of the session: what was done waits in this file until it is back.
    void             keepIn(const QString& file);
    QString          redoText() const { return m_redo.isEmpty() ? QString() : m_redo.last().title; }

  signals:
    void changed();
    void progress();
    void undoChanged();
    void finished(const QStringList& made, const QString& into, const QString& verb); // to select what is new
    void troubled(const QStringList& troubles);
    void asking(QObject* job);

  private:
    struct Deed {
        QString     title;
        QList<Step> steps;
    };
    Job* start(const Order& order, bool again = false);
    void reverse(QList<Deed>& stack, bool again);
    void over(Job* job, bool again);
    void write() const;

    QThreadPool     m_slow, m_fast;
    QList<QObject*> m_jobs;
    QList<Deed>     m_undo, m_redo;
    QTimer          m_tick;
    QString         m_file;
};
