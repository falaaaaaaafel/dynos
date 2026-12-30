// A pseudo terminal with a program in it.
#pragma once
#include <QByteArray>
#include <QObject>
#include <QSocketNotifier>
#include <QStringList>
#include <functional>
#include <memory>
#include <sys/types.h>

class Pty : public QObject {
    Q_OBJECT
  public:
    using QObject::QObject;
    ~Pty() override;

    // `environment` is all of it, as NAME=value. Gives what went wrong, or nothing.
    QString start(const QStringList& command, const QString& folder, const QStringList& environment, int cols, int rows);
    void    write(const QByteArray& bytes);
    void    resize(int cols, int rows, int width, int height); // the last two in pixels
    void    hangUp();
    bool    running() const { return m_child > 0; }
    pid_t   child() const { return m_child; }
    qsizetype unsent() const { return m_unsent.size(); } // the program does not read
    pid_t   foreground() const;                    // the program that has the keyboard now

    // Gets what the program writes. Nothing more is read before it returns, so a fast program waits for us.
    std::function<void(const char*, size_t)> heard;

  signals:
    void ended(int status);                        // as in the shell: 128 + signal if one ended it

  private:
    void read();
    void drain();
    void watch();
    void reap();
    int                              m_fd = -1, m_end = -1; // m_end can be read when the child has ended
    pid_t                            m_child = -1;
    QByteArray                       m_unsent;
    std::unique_ptr<QSocketNotifier> m_in, m_out, m_over;
};
