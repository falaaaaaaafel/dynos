// A program that works for us while the window goes on: ffmpeg, ffprobe, a recorder. It gets its arguments as a list,
// never through a shell, runs behind the desktop, and is stopped together with all that it started.
#pragma once
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

struct Call {
    QString     program{};
    QStringList arguments{};
    QString     folder{};                                       // where it runs; empty: here
    bool        raw   = false;                                 // what it writes is data, not lines
    bool        front = false;                                 // it must keep up with the world: a recorder
    QByteArray  input{};                                       // what it reads
};

class Tool : public QObject {
    Q_OBJECT
  public:
    explicit Tool(QObject* parent = nullptr);
    ~Tool() override;
    void       start(const Call& call);
    void       stop();                                         // at once; done() is still said
    void       finish(int patience = 8000);                    // asks it to end in good order (SIGINT), and stops it if it does not within so many ms
    void       pause(bool on);
    bool       running() const { return m_process.state() != QProcess::NotRunning; }
    bool       stopped() const { return m_stopped; }           // we ended it
    bool       forced() const { return m_forced; }             // finish() had to stop it
    QByteArray said() const { return m_said; }                 // all lines of its output, up to a megabyte

    static QString path(const QString& program);               // empty: it is not installed
    static QString missing(const QStringList& programs);       // "ffmpeg is not installed."; empty if all are there

  signals:
    void line(const QByteArray& text);                         // of both outputs
    void data(const QByteArray& bytes);                        // of the first one, if raw
    void done(const QString& trouble);                         // once for each start; empty if it went well

  private:
    void     hear(QProcess::ProcessChannel channel);
    void     end();
    void     tell(int signal);
    QProcess   m_process;
    Call       m_call;
    QByteArray m_rest[2], m_said, m_last;                      // unfinished lines, all lines, the last word about errors
    QTimer     m_patience;
    qint64     m_group = 0;
    bool       m_stopped = false, m_forced = false, m_waits = false;
};
