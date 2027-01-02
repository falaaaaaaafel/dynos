// What QML sees as `vault`: the files, the queue, the places, and what goes in and out of the clipboard and by dragging.
#pragma once
#include "Details.hpp"
#include "Listing.hpp"
#include "Places.hpp"
#include "Queue.hpp"

class QMimeData;
class QQuickItem;

class Vault : public QObject {
    Q_OBJECT
    Q_PROPERTY(Queue* jobs READ jobs CONSTANT)
    Q_PROPERTY(Places* places READ places CONSTANT)
    Q_PROPERTY(bool canPaste READ canPaste NOTIFY clipboardChanged)
    Q_PROPERTY(QStringList cut MEMBER m_cut NOTIFY clipboardChanged) // waits to be moved, and is shown pale
    Q_PROPERTY(bool quiet MEMBER quiet CONSTANT)               // started by D-Bus: no window until somebody asks for one
    Q_PROPERTY(QString home READ home CONSTANT)

  public:
    explicit Vault(QObject* parent = nullptr);
    bool    quiet = false;
    Queue*  jobs() { return &m_jobs; }
    Places* places() { return &m_places; }
    QString home() const;
    bool    canPaste() const;

    Q_INVOKABLE Listing* listing() { return new Listing; }     // QML owns it, and lets go of it
    Q_INVOKABLE Details* details() { return new Details; }

    Q_INVOKABLE void    copy(const QStringList& paths, bool cut = false);
    Q_INVOKABLE void    paste(const QString& into, bool move = false);
    Q_INVOKABLE void    take(const QStringList& urls, const QString& into, const QString& verb); // dropped; verb: copy move link, or empty for what is usual
    Q_INVOKABLE QString usual(const QStringList& paths, const QString& into) const; // on the same disk "move", else "copy"
    // Once the desktop has the pointer, the window hears neither where it goes nor that the button was let go. Whoever still counted
    // on that would lift the files again with every move until then, and take the next press for the old one.
    Q_INVOKABLE void    letGo(const QQuickItem* in) const;
    Q_INVOKABLE bool    drag(QQuickItem* from, const QStringList& paths, QObject* picture); // to other windows; true if it was taken

    Q_INVOKABLE void         open(const QStringList& paths);
    Q_INVOKABLE bool         unpack(const QString& path);      // what is in it comes beside it; false: it is not an archive that we open
    Q_INVOKABLE QVariantList apps(const QString& mime) const;
    Q_INVOKABLE void         openWith(const QString& app, const QStringList& paths, bool always = false);
    Q_INVOKABLE bool         hasTerminal() const;
    Q_INVOKABLE void         terminal(const QString& folder);
    Q_INVOKABLE bool         sendsFiles() const;
    Q_INVOKABLE void         setOpener(const QString& app, const QString& path); // for all files of its kind, without opening it
    Q_INVOKABLE QString      original(const QString& path) const; // what a link leads to; empty if it is no link or leads nowhere
    Q_INVOKABLE void         sendFiles(const QStringList& paths);
    Q_INVOKABLE bool         canPrint(const QStringList& mimes) const;
    Q_INVOKABLE void         print(const QStringList& paths);

    Q_INVOKABLE QVariantList targets(const QStringList& mimes) const; // see Convert
    Q_INVOKABLE QString      downloads() const;                // the folder; empty if this home has none of its own
    Q_INVOKABLE QVariantMap  tidying(const QString& by, int days) const; // what Tidy would do: { groups: [{ folder, files: [name], more, sizeText }], what, folders, wrong }
    Q_INVOKABLE int          untidies() const;                 // how many files the last tidying moved that can still be put back
    Q_INVOKABLE QStringList  formats() const;                  // of archives
    Q_INVOKABLE bool         isArchive(const QString& mime) const;
    Q_INVOKABLE QVariantList renamed(const QStringList& paths, const QVariantMap& how) const; // [{ from, to, wrong }]
    Q_INVOKABLE QString      wrongName(const QString& name) const;
    Q_INVOKABLE QVariantList templates() const;                // [{ name, path }]
    Q_INVOKABLE QVariantList colours() const;                  // of the tags
    Q_INVOKABLE QVariantList groups() const;                   // [{ id, name }], kinds to search for
    Q_INVOKABLE QVariantMap  entry(const QString& path) const;
    Q_INVOKABLE QVariantList way(const QString& path) const;   // [{ name, path }], from the top down to it
    Q_INVOKABLE QString      search(const QVariantMap& query) const; // as a location
    Q_INVOKABLE QVariantMap  query(const QString& location) const;

  signals:
    void clipboardChanged();
    void problem(const QString& what);
    void wanted(const QString& location, const QStringList& picks); // another app or a second start wants a window
    void infoWanted(const QStringList& paths);
    void lookWanted(const QString& path);

  private:
    QStringList paths(const QMimeData* data) const;
    Queue       m_jobs;
    Places      m_places;
    QStringList m_cut;
};
