// What all windows share: what was played last, films on their way out, the recorder, and who may use what.
#pragma once
#include "Chooser.hpp"
#include "Desktop.hpp"
#include "Memory.hpp"
#include "Mpris.hpp"
#include "Player.hpp"
#include "Queue.hpp"
#include "Recorder.hpp"
#include "Stills.hpp"

class Photon : public QObject {
    Q_OBJECT
    Q_PROPERTY(Queue* queue READ queue CONSTANT)
    Q_PROPERTY(Recorder* recorder READ recorder CONSTANT)
    Q_PROPERTY(Recorder* eye READ eye CONSTANT)                // the camera as a small picture in the corner, while the screen is recorded
    Q_PROPERTY(Desktop* desktop READ desktop CONSTANT)
    Q_PROPERTY(Chooser* chooser READ chooser CONSTANT)
    Q_PROPERTY(bool isPrivate READ isPrivate WRITE setPrivate NOTIFY privateChanged)
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged) // [{path, title, at, length, film}]
  public:
    explicit Photon(QObject* parent = nullptr);
    Q_PROPERTY(bool leaves MEMBER leaves CONSTANT)             // another Photon does what was wanted: this one ends
    bool leaves = false;
    ~Photon() override;
    Queue*       queue() const { return m_queue; }
    Recorder*    recorder() const { return m_recorder; }
    Recorder*    eye() const { return m_eye; }
    Desktop*     desktop() const { return m_desktop; }
    Chooser*     chooser() const { return m_chooser; }
    Fetcher*     fetcher() const { return m_fetcher; }
    bool         isPrivate() const { return m_private; }
    void         setPrivate(bool on);
    QVariantList recent() const { return m_private ? QVariantList() : m_memory.recent(); }

    Q_INVOKABLE Player*     make();                            // for a new window
    Q_INVOKABLE void        done(Player* p);                   // its window has closed
    Q_INVOKABLE void        used(Player* p);                   // its window is in front
    Q_INVOKABLE void        clearRecent();
    Q_INVOKABLE void        forget(const QString& path);
    Q_INVOKABLE void        keep();                            // writes down what is remembered

    Q_INVOKABLE QString     still(const QString& path, double at, int high) const { return Stills::address(path, at, high); }
    Q_INVOKABLE void        findBars(Player* p);               // cuts them off, or says that there are none
    Q_INVOKABLE QVariantMap plan(Player* p, const QVariantMap& wish) const; // {ready, trouble, how, bytes, seconds, wide, high}
    Q_INVOKABLE QString     exportTo(Player* p, const QVariantMap& wish, const QString& target); // what is wrong; empty: it is on its way
    Q_INVOKABLE QString     save(Player* p, bool exact, const QString& target);
    Q_INVOKABLE QString     proposal(Player* p, const QString& ending, const QString& note = {}) const; // a path that is free, beside the film
    Q_INVOKABLE QString     savePicture(Player* p, const QString& target); // the one that is seen; "": among the pictures. Gives where it is, or ""
    Q_INVOKABLE bool        copyPicture(Player* p);
    Q_INVOKABLE void        copyFile(const QString& path);
    Q_INVOKABLE void        show(const QString& path);         // in the file manager

    Q_INVOKABLE static QStringList beside(const QString& path); // the films or songs of its folder, itself among them
    Q_INVOKABLE static QString clock(double seconds, int digits = 0);
    Q_INVOKABLE static QString size(double bytes);
    Q_INVOKABLE static QString url(const QString& path);
    Q_INVOKABLE static QString local(const QString& url);
    Q_INVOKABLE static QString wrongAddress(const QString& text);
    Q_INVOKABLE static QString name(const QString& path);

  signals:
    void privateChanged();
    void recentChanged();
    void wanted(const QStringList& what);                      // somebody else wants something to be opened
    void recordWanted(const QString& kind);
    void raiseWanted();
    void quitWanted();
    void said(const QString& text);

  private:
    Film       filmOf(Player* p) const;
    Plan       planOf(Player* p, const Wish& wish, bool exact = false) const;
    Wish       alike(Player* p, const QString& to) const;
    Memory     m_memory;
    Queue*     m_queue;
    Desktop*   m_desktop;
    Recorder*  m_recorder;
    Recorder*  m_eye;
    Chooser*   m_chooser;
    Fetcher*   m_fetcher;
    Mpris*     m_mpris;
    bool       m_private = false;
};
