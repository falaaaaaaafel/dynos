// Edits the film that is open: every change can be undone, and the file itself is never touched. What comes out is made
// by the Queue, from film() and facts().
#pragma once
#include "Bake.hpp"
#include "Facts.hpp"
#include "Film.hpp"
#include <QHash>
#include <QSet>
#include <QImage>
#include <QObject>
#include <QStringList>

class Player;

class Cutter : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool can READ can NOTIFY changed)               // a file on this computer, with an end
    Q_PROPERTY(bool active READ active NOTIFY changed)         // it is not as the file is
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY changed)
    Q_PROPERTY(QVariantMap film READ map NOTIFY changed)       // see Film::toMap
    Q_PROPERTY(int chosen MEMBER m_chosen WRITE choose NOTIFY chosenChanged) // a piece; −1: none
    Q_PROPERTY(bool cropping MEMBER m_cropping WRITE setCropping NOTIFY croppingChanged) // all of the picture is shown
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString undoName READ undoName NOTIFY changed)
    Q_PROPERTY(QString redoName READ redoName NOTIFY changed)
    Q_PROPERTY(QVariantMap saving READ saving NOTIFY savingChanged) // {ready, smart, again, lossless, why, moved}: how it can be saved
  public:
    explicit Cutter(Player* player);
    const Film&                 film() const { return m_film; }
    const QHash<QString, Facts>& facts() const { return m_facts; }
    Film                        onKeys() const;                // the film with its cuts on key frames
    Cuts                          cuts(const QString& to) const; // exact, with only the pictures around the cuts encoded; after prepare()
    QHash<QString, QList<double>> keys() const;
    bool                        can() const;
    bool                        active() const { return !m_original.pieces.isEmpty() && m_film != m_original; }
    bool                        unsaved() const { return active() && m_film != m_saved; }
    bool                        cropping() const { return m_cropping; }
    QVariantMap                 map() const { return m_film.toMap(); }
    double                      sourceLength() const { return m_original.pieces.isEmpty() ? 0 : m_original.pieces.first().to; }
    double                      gainAt(double film) const;     // of its piece, with its fades
    QImage                      finished(QImage raw, double at) const; // a picture of the file as it is in the film

    void        start(const QString& path, double length);     // another file
    void        forget();
    void        saved() { m_saved = m_film; emit changed(); }
    void        choose(int piece);
    void        setCropping(bool on);
    bool        canUndo() const { return !m_undo.isEmpty(); }
    bool        canRedo() const { return !m_redo.isEmpty(); }
    QString     undoName() const { return m_undo.isEmpty() ? QString() : m_undo.last().name; }
    QString     redoName() const { return m_redo.isEmpty() ? QString() : m_redo.last().name; }
    QVariantMap saving() const { return m_saving; }

    Q_INVOKABLE void   undo();
    Q_INVOKABLE void   redo();
    Q_INVOKABLE void   revert();                               // to the file as it is; can be undone too
    Q_INVOKABLE void   hold(bool on);                          // one drag is one step
    Q_INVOKABLE bool   split(double at);
    Q_INVOKABLE bool   remove(int piece);
    Q_INVOKABLE bool   removeRange(double from, double to);
    Q_INVOKABLE bool   keepRange(double from, double to);
    Q_INVOKABLE bool   move(int piece, int to);
    Q_INVOKABLE bool   trim(int piece, double from, double to); // of its file
    Q_INVOKABLE void   append(const QStringList& files, int at = -1); // comes a moment later, when their length is known
    Q_INVOKABLE bool   set(int piece, const QString& what, double value); // speed, volume, fadeIn, fadeOut
    Q_INVOKABLE void   muteRange(double from, double to);
    Q_INVOKABLE void   rotate(int by);
    Q_INVOKABLE void   flip(bool sideways);
    Q_INVOKABLE void   crop(double x, double y, double w, double h); // as shares; 0, 0, 1, 1: all of it
    Q_INVOKABLE void   silence(bool on);
    Q_INVOKABLE void   replaceSound(const QString& file, double at = 0); // empty: its own again
    Q_INVOKABLE int    addTitle(const QString& text, double from, double to);
    Q_INVOKABLE void   setTitle(int i, const QVariantMap& what);
    Q_INVOKABLE void   removeTitle(int i);
    Q_INVOKABLE int    addPatch(double from, double to);
    Q_INVOKABLE void   setPatch(int i, const QVariantMap& what);
    Q_INVOKABLE void   removePatch(int i);
    Q_INVOKABLE double fadeAt(double film) const;              // 1: as it is, 0: dark
    Q_INVOKABLE double startOf(int piece) const { return m_film.start(piece); }
    Q_INVOKABLE double lengthOf(const QString& source) const;  // of a file that is in it
    Q_INVOKABLE void   prepare();                              // finds out how it can be saved: saving()

  signals:
    void changed();
    void chosenChanged();
    void croppingChanged();
    void savingChanged();
    void said(const QString& text);

  private:
    struct Step { QString name; Film film; };
    bool put(const Film& now, const QString& name);
    void learn(const QString& path, std::function<void(const Facts&)> then = {});
    void judge();

    Player*                       m_player;
    Film                          m_film, m_original, m_saved;
    QList<Step>                   m_undo, m_redo;
    QHash<QString, Facts>         m_facts;
    Bake::Marks                   m_marks;                     // the pictures near the cuts
    QSet<QString>                 m_asked;                     // "path at"
    int                           m_chosen = -1, m_waits = 0;
    bool         m_wants = false;                              // to know how it can be saved, as soon as its files are known
    bool                          m_cropping = false, m_held = false, m_heldOne = false;
    QVariantMap                   m_saving;
};
