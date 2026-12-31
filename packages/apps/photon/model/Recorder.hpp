// Records from the camera, from microphones and from the screen. A recording is a row of Matroska files in a folder of
// its own, a new one after each pause; at the end they are put together without encoding again. If the power fails,
// or the disk is full, what was recorded is still there: see leftovers().
#pragma once
#include "Take.hpp"
#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariant>

class Desktop;
class Queue;

class Recorder : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)   // "", ready, counting, recording, paused, finishing
    Q_PROPERTY(QString kind READ kind NOTIFY stateChanged)     // film, sound, screen
    Q_PROPERTY(QVariantList cameras READ cameras NOTIFY devicesChanged)         // [{id, name}]
    Q_PROPERTY(QVariantList microphones READ microphones NOTIFY devicesChanged)
    Q_PROPERTY(QVariantMap shot READ shot NOTIFY shotChanged)  // what is chosen, see Take::Shot, and countdown
    Q_PROPERTY(int count READ count NOTIFY counted)            // seconds until it begins
    Q_PROPERTY(double seconds READ seconds NOTIFY ticked)
    Q_PROPERTY(double bytes READ bytes NOTIFY ticked)
    Q_PROPERTY(double rms READ rms NOTIFY heard)               // dBFS
    Q_PROPERTY(double peak READ peak NOTIFY heard)
    Q_PROPERTY(double hold READ hold NOTIFY heard)             // the highest of the last two seconds
    Q_PROPERTY(bool clipped READ clipped NOTIFY heard)         // it reached 0 dBFS
    Q_PROPERTY(bool seen READ seen NOTIFY stateChanged)        // pictures of the camera come in
    Q_PROPERTY(QString trouble READ trouble NOTIFY stateChanged)
    Q_PROPERTY(QVariantList leftovers READ leftovers NOTIFY leftoversChanged) // [{folder, when, size}]
    Q_PROPERTY(bool windowRecorder READ windowRecorder CONSTANT) // windows, and films without the pointer
  public:
    Recorder(Queue* queue, Desktop* desktop, QObject* parent = nullptr);
    ~Recorder() override;
    QString      state() const { return m_state; }
    QString      kind() const { return m_shot.value("kind").toString(); }
    QVariantList cameras() const { return m_cameras; }
    QVariantList microphones() const { return m_microphones; }
    QVariantMap  shot() const { return m_shot; }
    int          count() const { return m_count; }
    double       seconds() const;
    double       bytes() const { return m_bytes; }
    double       rms() const { return m_rms; }
    double       peak() const { return m_peak; }
    double       hold() const { return m_hold; }
    bool         clipped() const { return m_clipped; }
    bool         seen() const { return !m_picture.isNull(); }
    QString      trouble() const { return m_trouble; }
    QVariantList leftovers() const { return m_leftovers; }
    bool         windowRecorder() const;
    const QImage&       picture() const { return m_picture; }
    const QList<float>& past() const { return m_past; }        // RMS every 50 ms, the newest last

    Q_INVOKABLE void prepare(const QString& kind);             // looks for devices, shows and listens
    Q_INVOKABLE void peek();                                   // only the picture of the camera, without a sound
    Q_INVOKABLE void set(const QString& name, const QVariant& value);
    Q_INVOKABLE void choose(const QString& what);              // the user points at a "region" or a "window"
    Q_INVOKABLE void start();
    Q_INVOKABLE void pause(bool on);
    Q_INVOKABLE void finish();
    Q_INVOKABLE void giveUp();                                 // nothing is kept
    Q_INVOKABLE void close();                                  // no camera, no microphone any more
    Q_INVOKABLE void findLeftovers();
    Q_INVOKABLE void rescue(const QString& folder);
    Q_INVOKABLE void discard(const QString& folder);
    static QString   place(const QString& kind);               // where recordings go: Movies or Music
    static QString   script();                                 // the window recorder of DynoShell

  signals:
    void stateChanged();
    void devicesChanged();
    void shotChanged();
    void counted();
    void ticked();
    void heard();
    void pictured();
    void leftoversChanged();
    void finished(const QString& path);                        // it is there, or it is being put together
    void saved(const QString& path, const QString& trouble);

  private:
    void findCameras();
    void go(const QString& state);
    void begin(double wait);                                   // the next file
    void look();                                               // shows and listens only
    void launch(const Call& call);
    void over(const QString& trouble);                         // the program has ended
    void wrap();
    void feel(const QByteArray& samples);
    void level(double rms, double peak, double seconds);
    void mixers(bool on, std::function<void()> then = {});
    void join(const QString& folder, const QStringList& parts, const QString& kind, const QString& name);

    Queue*        m_queue;
    Desktop*      m_desktop;
    QString       m_state, m_trouble, m_folder, m_name;
    QVariantMap   m_shot;
    QVariantList  m_cameras, m_microphones, m_leftovers;
    Tool          m_tool;
    QStringList   m_parts, m_modules;
    QByteArray    m_frame, m_rest;
    QImage        m_picture;
    QTimer        m_tick, m_countdown;
    QElapsedTimer m_since;                                     // of this file
    double        m_before = 0, m_bytes = 0;                   // seconds in the files before this one
    int           m_count = 0;
    double        m_rms = -120, m_peak = -120, m_hold = -120, m_top = -120;
    qint64        m_held = 0;
    bool          m_clipped = false, m_writes = false, m_begins = false, m_shows = false, m_asked = false;
    bool          m_wanted = false;                            // "Record" was pressed and nothing is written yet: until then nobody else may have the devices
    bool          m_card = false, m_soft = false;              // the graphics processor encodes; it was tried and could not
    QString       m_next;                                      // what comes when the program has ended: look, begin, wrap, close, giveUp
    QList<float>  m_past;
};
