// What a view shows: a folder, the Trash, what was found, what has a tag. It reads in the background, sorts, groups and
// knows what is chosen. Views ask for lines by their number and are told by `changed` when these are others.
#pragma once
#include "Search.hpp"
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QSet>
#include <QTimer>

class Listing : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString location READ location WRITE setLocation NOTIFY locationChanged) // "/a/folder", "trash:", "recent:", "tag:Red", "search:{…}"
    Q_PROPERTY(QString title READ title NOTIFY locationChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY locationChanged)                       // where new things go; empty if nothing can
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int revision MEMBER m_revision NOTIFY changed)
    Q_PROPERTY(QVariantList sections MEMBER m_sections NOTIFY changed)                  // [{ title, first, count }]
    Q_PROPERTY(bool busy MEMBER m_busy NOTIFY busyChanged)
    Q_PROPERTY(QString error MEMBER m_error NOTIFY changed)
    Q_PROPERTY(QString room MEMBER m_room NOTIFY changed)                               // free on this disk
    Q_PROPERTY(QString sort MEMBER m_sort WRITE setSort NOTIFY arrangedChanged)         // name kind modified created size tags
    Q_PROPERTY(bool backwards MEMBER m_backwards WRITE setBackwards NOTIFY arrangedChanged)
    Q_PROPERTY(QString grouping MEMBER m_grouping WRITE setGrouping NOTIFY arrangedChanged) // "" kind date size tag
    Q_PROPERTY(bool foldersFirst MEMBER m_foldersFirst WRITE setFoldersFirst NOTIFY arrangedChanged)
    Q_PROPERTY(bool hidden MEMBER m_hidden WRITE setHidden NOTIFY arrangedChanged)
    Q_PROPERTY(int picks READ picks NOTIFY picksChanged)
    Q_PROPERTY(int current READ current NOTIFY picksChanged)                            // where the keys go on from; -1: nowhere

  public:
    explicit Listing(QObject* parent = nullptr);
    ~Listing() override;

    QString location() const { return m_location; }
    void    setLocation(const QString& to);
    QString title() const;
    QString folder() const { return m_location.startsWith('/') ? m_location : QString(); }
    int     count() const { return int(m_rows.size()); }
    int     picks() const { return int(m_picked.size()); }
    int     current() const { return indexOf(m_current); }
    void    setSort(const QString& s) { set(m_sort, s); }
    void    setBackwards(bool b) { set(m_backwards, b); }
    void    setGrouping(const QString& g) { set(m_grouping, g); }
    void    setFoldersFirst(bool f) { set(m_foldersFirst, f); }
    void    setHidden(bool h);

    Q_INVOKABLE QVariantMap get(int i) const;                  // with `depth` and `open` for unfolded folders
    Q_INVOKABLE int         indexOf(const QString& path) const { return m_places.value(path, -1); }
    Q_INVOKABLE int         seek(const QString& typed) const;  // the first whose name begins so, or comes next
    Q_INVOKABLE void        unfold(int i, bool open);
    Q_INVOKABLE void        reload();

    Q_INVOKABLE bool         isPicked(int i) const { return i >= 0 && i < count() && m_picked.contains(m_rows[i].entry.path); }
    Q_INVOKABLE void         pick(int i, bool toggle = false, bool range = false);
    Q_INVOKABLE void         pickMany(const QList<int>& all, bool toggle = false); // toggle: against what was chosen before
    Q_INVOKABLE void         pickPaths(const QStringList& paths); // also those that are only on their way
    Q_INVOKABLE void         pickAll();
    Q_INVOKABLE void         pickNone();
    Q_INVOKABLE void         holdPicks() { m_before = m_picked; } // a rubber band begins
    Q_INVOKABLE QStringList  paths() const;                    // the chosen, in their order
    Q_INVOKABLE QVariantList chosen(int most = 1000) const;    // the same with all there is to say
    Q_INVOKABLE QString      summary() const;                  // "3 of 20 selected, 1.2 MB"

  signals:
    void locationChanged();
    void changed();
    void busyChanged();
    void arrangedChanged();
    void picksChanged();
    void appeared(int index);                                  // what pickPaths() waited for is there: show it

  private:
    struct Row {
        Entry entry;
        int   depth = 0;
        bool  open  = false;
    };
    struct Reading {
        QString      folder;
        QList<Entry> entries;
        QString      error;
        bool         gone = false;
    };
    template <class T> void set(T& what, const T& to) {
        if (what == to)
            return;
        what = to;
        emit arrangedChanged();
        arrange();
    }
    void                    read(const QString& folder);
    void                    look();                            // for a location that is no folder
    void                    arrived(const Reading& r);
    void                    arrange();
    void                    lay(const QString& folder, int depth);
    bool                    before(const Entry& a, const Entry& b) const;
    std::pair<int, QString> section(const Entry& e) const;
    void                    work(bool busy);

    QString                        m_location, m_error, m_room, m_sort = "name", m_grouping, m_current, m_anchor;
    QHash<QString, QList<Entry>>   m_read;                     // each folder that is shown; what is no folder under its location
    QSet<QString>                  m_open, m_under, m_again;   // unfolded; being read; changed while it was read
    QList<Row>                     m_rows;
    QHash<QString, int>            m_places;
    QVariantList                   m_sections;
    QSet<QString>                  m_picked, m_before;
    QStringList                    m_wanted;
    bool                           m_busy = false, m_backwards = false, m_foldersFirst = true, m_hidden = false, m_seen = false;
    int                            m_revision = 0;
    quint64                        m_turn = 0;                 // of the location: what comes for an earlier one is dropped
    quint64                        m_sought = 0;               // the turn of the search
    QFileSystemWatcher             m_watch;
    QSet<QString>                  m_stale;
    QTimer                         m_soon;
    QElapsedTimer                  m_since;                    // the first change that was not looked at yet
    QElapsedTimer                  m_reading;
    qint64                         m_took = 0;                 // ms from the start of a reading to the lines on the screen
    Stop                           m_stop;
    QFutureWatcher<QList<Entry>>   m_found;
};
