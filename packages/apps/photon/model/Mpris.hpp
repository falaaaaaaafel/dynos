// What plays, for the island of dynOS, for media keys and for all else that speaks MPRIS (org.mpris.MediaPlayer2). It
// speaks for one player: the window that was used last. While something is recorded it speaks for the recorder.
#pragma once
#include "Player.hpp"
#include "Recorder.hpp"
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QPointer>

class Mpris : public QObject {
    Q_OBJECT
  public:
    explicit Mpris(Recorder* recorder, QObject* parent = nullptr);
    void    setPlayer(Player* p);
    Player* player() const { return m_player; }
    void    enter();                                           // on the bus; at the first film, not before
    bool    recording() const;
    QVariantMap     all() const;                               // the properties of the player, as MPRIS names them
    QVariantMap     metadata() const;
    static QVariantMap changes(const QVariantMap& before, const QVariantMap& now); // without the position, which nobody is told

    QPointer<Player>   m_player;
    QPointer<Recorder> recorder;

  signals:
    void raise();
    void quit();
    void seeked(qlonglong at);

  private:
    void tell();
    QVariantMap m_told;
    bool        m_in = false;
};

class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes)
    Q_PROPERTY(bool CanRaise READ yes)
    Q_PROPERTY(bool HasTrackList READ no)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ entry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ schemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ types)
  public:
    explicit MprisRoot(Mpris* m) : QDBusAbstractAdaptor(m), m_mpris(m) {}
    bool        yes() const { return true; }
    bool        no() const { return false; }
    QString     identity() const { return "Photon"; }
    QString     entry() const { return "org.dynos.Photon"; }
    QStringList schemes() const { return {"file", "http", "https", "rtsp"}; }
    QStringList types() const { return {"video/mp4", "video/x-matroska", "video/webm", "audio/mpeg", "audio/flac", "audio/mp4"}; }

  public slots:
    void Raise() { emit m_mpris->raise(); }
    void Quit() { emit m_mpris->quit(); }

  private:
    Mpris* m_mpris;
};

class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QString LoopStatus READ loop WRITE setLoop)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ slowest)
    Q_PROPERTY(double MaximumRate READ fastest)
    Q_PROPERTY(bool CanGoNext READ canNext)
    Q_PROPERTY(bool CanGoPrevious READ canPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPlay)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl)
  public:
    explicit MprisPlayer(Mpris* m);
    QString     status() const { return get("PlaybackStatus").toString(); }
    QString     loop() const { return get("LoopStatus").toString(); }
    double      rate() const { return get("Rate").toDouble(); }
    bool        shuffle() const { return get("Shuffle").toBool(); }
    QVariantMap metadata() const { return m_mpris->metadata(); }
    double      volume() const { return get("Volume").toDouble(); }
    qlonglong   position() const;
    double      slowest() const { return 0.25; }
    double      fastest() const { return 4; }
    bool        canNext() const { return get("CanGoNext").toBool(); }
    bool        canPrevious() const { return get("CanGoPrevious").toBool(); }
    bool        canPlay() const { return get("CanPlay").toBool(); }
    bool        canSeek() const { return get("CanSeek").toBool(); }
    bool        canControl() const { return true; }
    void        setLoop(const QString& how);
    void        setRate(double r);
    void        setShuffle(bool on);
    void        setVolume(double v);

  public slots:
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong by);
    void SetPosition(const QDBusObjectPath& track, qlonglong at);
    void OpenUri(const QString& uri);

  signals:
    void Seeked(qlonglong at);

  private:
    QVariant get(const char* name) const { return m_mpris->all().value(name); }
    Player*  p() const { return m_mpris->player(); }
    Mpris*   m_mpris;
};
