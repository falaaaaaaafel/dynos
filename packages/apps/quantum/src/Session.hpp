// A shell and its screen. It lives on when it is moved to another pane, tab or window; a Term shows it.
#pragma once
#include "Pty.hpp"
#include "Screen.hpp"
#include <QProcessEnvironment>
#include <QTimer>
#include <QVariant>

class Session : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY changed)          // what it is called, in a few words
    Q_PROPERTY(QString place READ place NOTIFY changed)          // where it is: the folder in one word, and the computer if it is another
    Q_PROPERTY(QString shell MEMBER m_shell NOTIFY changed)      // what was begun in it: the shell, or the command
    Q_PROPERTY(QString folder MEMBER m_folder NOTIFY changed)
    Q_PROPERTY(QString host MEMBER m_host NOTIFY changed)        // empty: this computer
    Q_PROPERTY(QString branch MEMBER m_branch NOTIFY changed)
    Q_PROPERTY(QString program MEMBER m_program NOTIFY changed)  // that has the keyboard; empty: the shell itself
    Q_PROPERTY(double load MEMBER m_load NOTIFY changed)         // of all its programs: 1 is one processor
    Q_PROPERTY(double memory MEMBER m_memory NOTIFY changed)     // bytes
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(int status MEMBER m_status NOTIFY changed)        // of the shell, once it has ended
    Q_PROPERTY(QString failure MEMBER m_failure NOTIFY changed)  // why it did not begin
    Q_PROPERTY(bool watched READ watched WRITE setWatched NOTIFY changed) // someone looks at program, load and memory

  public:
    // How a shell is begun so that it tells where a command begins and ends, without a change to any file of the user.
    static QStringList begin(const QString& shell, const QString& scripts, QProcessEnvironment& e);

    // `scripts` is the folder with the marks for the shells. No command: the shell of the user.
    Session(QStringList command, QString folder, QString scripts, QObject* parent = nullptr);
    ~Session() override;

    Screen&       screen() { return m_screen; }
    const Screen& screen() const { return m_screen; }
    QString       title() const;
    QString       place() const;
    bool          running() const { return m_pty.running(); }
    bool          watched() const { return m_watched; }
    void          setWatched(bool on);
    void          setGreets(bool on) { m_greets = on; }  // before it begins: the shell shows what this computer is
    void          resize(int cols, int rows, int width, int height); // it begins with its first size

    Q_INVOKABLE void         write(const QByteArray& bytes) { m_pty.write(bytes); }
    Q_INVOKABLE void         paste(const QString& text) { m_pty.write(m_screen.paste(text)); }
    Q_INVOKABLE void         clear();
    Q_INVOKABLE void         rename(const QString& name);        // nothing: as before
    Q_INVOKABLE void         leave() { deleteLater(); }          // nobody needs it any more; the shell gets a SIGHUP
    Q_INVOKABLE bool         busy() const;                       // a program runs in it that would be lost
    Q_INVOKABLE QString      here() const { return m_here; }     // the last folder on this computer
    Q_INVOKABLE QVariantList commands() const;                   // that ran here, the newest first

  signals:
    void changed();
    void output();                                               // the screen is another one
    void rang();
    void clipboardWanted(const QString& text);
    void announced(const QString& title, const QString& body);
    void finished(const QString& command, int exit, double seconds);
    void ended();

  private:
    struct Ears;
    QStringList environment(QStringList& command) const;
    void        look();                                          // at the programs

    QStringList m_command;
    QString     m_folder, m_here, m_scripts, m_title, m_name, m_host, m_branch, m_program, m_shell, m_failure;
    std::unique_ptr<Ears> m_ears;
    Screen      m_screen;
    Pty         m_pty;
    QTimer      m_look;
    double      m_load = 0, m_memory = 0, m_seconds = -1;        // of the processors, when they were last asked
    qint64      m_asked = 0;
    int         m_status = -1;
    bool        m_begun = false, m_watched = false, m_told = false;                 // the shell itself tells the folder
    bool                    m_greets = false;
};
