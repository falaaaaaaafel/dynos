// What the installer's window asks of the system. The work itself is done by two scripts, which also run by hand:
// space.py says where dynOS may go, and install puts it there. QML sees this as `setup`.
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QVariant>

class Setup : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList places MEMBER m_places NOTIFY changed)   // as space.py writes them, those that erase nothing first
    Q_PROPERTY(bool looking MEMBER m_looking NOTIFY changed)         // still reading the disks
    Q_PROPERTY(bool working MEMBER m_working NOTIFY changed)
    Q_PROPERTY(double done MEMBER m_done NOTIFY changed)             // 0..1
    Q_PROPERTY(QString step MEMBER m_step NOTIFY changed)
    Q_PROPERTY(int left MEMBER m_left NOTIFY changed)                // minutes, −1: nobody knows yet
    Q_PROPERTY(QVariantList zones READ zones CONSTANT)               // every city of the time zones: { id, city, country, offset, label }
    Q_PROPERTY(QString zone READ zone CONSTANT)                      // the one to begin with
    Q_PROPERTY(bool plugged READ plugged NOTIFY changed)             // on the charger, or without a battery at all

  public:
    // `scripts` and `power` are other folders in the tests; `asRoot` goes before each command.
    explicit Setup(QObject* parent = nullptr, QString scripts = "/usr/local/lib/dynos", QStringList asRoot = {"sudo", "-n"}, QString power = "/sys/class/power_supply");
    ~Setup() override;

    Q_INVOKABLE void    look();
    Q_INVOKABLE QString accountFor(const QString& name) const;       // "Ada Lovelace" → "ada"
    Q_INVOKABLE bool    nameFits(const QString& name) const;
    Q_INVOKABLE bool    accountFits(const QString& account) const;
    Q_INVOKABLE void    begin(const QString& place, const QString& name, const QString& account, const QString& zone, const QString& password);
    Q_INVOKABLE void    restart();
    Q_INVOKABLE QVariantList zonesFor(const QString& words, int most) const;   // what fits best comes first
    QVariantList        zones() const;
    QString             zone() const;
    bool                plugged() const;
    static int          minutesLeft(double done, double seconds);    // from how fast it went so far

  signals:
    void changed();
    void over(bool good, const QString& why);

  private:
    void          read();
    QString       m_scripts, m_power, m_step, m_why;
    QStringList   m_asRoot;
    QVariantList  m_places;
    QProcess      m_eye, m_hand;
    QElapsedTimer m_clock;
    bool          m_looking = false, m_working = false;
    double        m_done = 0;
    int           m_left = -1;
};
