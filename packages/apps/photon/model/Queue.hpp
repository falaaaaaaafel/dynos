// Films on their way out: one after the other, each with its progress, each can be stopped. What is made lies in a
// hidden folder beside the target until it is finished, so there is never half a film under the name one has chosen.
#pragma once
#include "Bake.hpp"
#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <memory>

class Queue : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int busy READ busy NOTIFY changed)              // waiting or working
    Q_PROPERTY(double progress READ progress NOTIFY changed)   // of all of them; −1: nothing to do
    Q_PROPERTY(QStringList hardware READ hardware NOTIFY hardwareChanged) // what the graphics processor encodes
    Q_PROPERTY(bool checked READ checked NOTIFY hardwareChanged)
  public:
    enum Role { Name = Qt::UserRole + 1, Says, State, Progress, Left, Path, Trouble, Id, Size };
    explicit Queue(QObject* parent = nullptr);
    ~Queue() override;
    int                    rowCount(const QModelIndex& = {}) const override { return count(); }
    QVariant               data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int                    count() const { return int(m_jobs.size()); }
    int                    busy() const;
    double                 progress() const;
    QStringList            hardware() const { return m_hardware; }
    bool                   frugal() const { return m_frugal; }          // H.264 by the encoder alone, for what is recorded while one works
    bool                   checked() const { return m_checks <= 0; }
    double                 speed(const QString& what) const { return m_speeds.value(what, 1).toDouble(); } // this computer against the estimate
    static QString         kindOf(const Wish& w) { return w.kind == "film" ? w.codec + (w.hardware ? "-hw" : "") : w.kind; }

    int  put(const Plan& plan, const QString& target, const QString& name, const QString& kind = {}, std::function<void(const QString& trouble)> then = {});
    Q_INVOKABLE void check();                                           // which encoders of the graphics processor work

    Q_INVOKABLE void pause(int id);
    Q_INVOKABLE void stop(int id);                             // waiting, working: it is given up; finished: out of the list
    Q_INVOKABLE void clear();                                  // all that is over
    Q_INVOKABLE void stopAll();

  signals:
    void changed();
    void hardwareChanged();
    void finished(int id, const QString& path, const QString& trouble);

  private:
    struct Job {
        int         id = 0;
        QString     name, target, kind, state = "waiting", trouble, says; // waiting, working, paused, done, failed, stopped
        Plan        plan;
        double      progress = 0, left = -1;
        qint64      bytes = 0;
        int         step = 0;
        bool        again = false;                             // it came out too large once
        std::function<void(const QString&)> then;
    };
    int  row(int id) const;
    void next();
    void work();                                               // the next step of the one that is worked on
    void fail(const QString& trouble);                         // a step went wrong: the slower way, if there is one
    void end(const QString& trouble);
    void tell(int row);

    QList<Job>                     m_jobs;
    int                            m_ids = 0, m_now = 0;       // the id that is worked on
    Tool                           m_tool;
    std::unique_ptr<QTemporaryDir> m_folder;
    QElapsedTimer                  m_clock, m_said;
    double                         m_done = 0, m_paused = 0;   // the weight of the steps that are done; ms it stood still
    QStringList                    m_hardware;
    bool                           m_frugal = false;
    int                            m_checks = 0;
    QVariantMap                    m_speeds;
};
