// A document: the leaves of a PDF, or pictures that were opened together. Everything that is done to it goes through change(), which
// keeps the state before; the files on the disk are written only by save().
#pragma once
#include "Finder.hpp"
#include "Leaf.hpp"
#include "Press.hpp"
#include "Work.hpp"
#include "core/Originals.hpp"

#include <QFileSystemWatcher>
#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QUrl>
#include <functional>

struct Loaded {                                                // what a thread made of a file
    enum Need { Nothing, Password, WrongPassword };
    QString     path, kind, trouble;
    Need        need = Nothing;
    SourcePtr   source;
    QList<Leaf> leaves;
};
Q_DECLARE_METATYPE(Loaded)

class Folio : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString kind READ kind CONSTANT)                // "pdf", "pictures"
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString path READ path NOTIFY changed)          // of the PDF, or of the picture that is looked at
    Q_PROPERTY(int count READ count NOTIFY laid)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(double currentLeaf READ currentLeaf NOTIFY currentChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(QString undoName READ undoName NOTIFY changed)
    Q_PROPERTY(QString redoName READ redoName NOTIFY changed)
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY changed)
    Q_PROPERTY(QVariantMap prints READ prints NOTIFY changed)
    Q_PROPERTY(QVariantList outline READ outline NOTIFY changed)
    Q_PROPERTY(QVariantList notes READ notes NOTIFY changed)
    Q_PROPERTY(Work* work READ work CONSTANT)
    Q_PROPERTY(Work* reader READ reader CONSTANT)
    Q_PROPERTY(Finder* finder READ finder CONSTANT)
    Q_PROPERTY(int version READ version NOTIFY changed)        // a new number whenever anything is different

  public:
    enum Role { LeafRole = Qt::UserRole + 1, WideRole, HighRole, RevRole, LabelRole, NameRole, DirtyRole, MarksRole, PathRole, MovingRole, ClearRole };
    Folio(QList<Loaded> files, std::shared_ptr<Originals> originals, QObject* parent = nullptr);
    ~Folio() override;

    static Loaded load(const QString& path, const QByteArray& password, const Originals* originals, const Work::Watch* watch = nullptr);
    static Loaded picture(const QImage& image, const QString& name); // from the clipboard or a camera
    static Loaded blank(const QSizeF& points, int pages = 1);
    static Loaded paged(const QByteArray& pdf, const QString& name); // a PDF that is in no file yet
    static Leaf   leafOf(const SourcePtr& source, int page);

    int                    rowCount(const QModelIndex& parent = {}) const override;
    QVariant               data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString      kind() const { return m_kind; }
    bool         pictures() const { return m_kind == "pictures"; }
    QString      title() const;
    QString      path() const;
    int          count() const { return int(m_now.leaves.size()); }
    int          current() const { return m_current; }
    void         setCurrent(int i);
    double       currentLeaf() const { return m_current >= 0 && m_current < count() ? double(m_now.leaves[m_current].id) : 0; }
    bool         dirty() const;
    QString      undoName() const { return m_past.isEmpty() ? QString() : m_past.last().first; }
    QString      redoName() const { return m_ahead.isEmpty() ? QString() : m_ahead.last().first; }
    int          version() const { return m_version; }
    QVariantMap  facts() const;
    QVariantMap  prints() const;
    QVariantList outline() const;
    QVariantList notes() const;
    Work*        work() { return &m_work; }
    Work*        reader() { return &m_reader; }
    Finder*      finder() { return &m_finder; }

    // ---- for C++ ----
    const State& state() const { return m_now; }
    const Leaf*  leaf(quint64 id) const;
    Leaf         seen(quint64 id) const;                       // with what is being drawn on it right now
    int          at(quint64 id) const;
    void         change(const QString& name, const std::function<void(State&)>& how, const QString& merge = {}); // `merge`: with the one before, if that has the same word and is fresh
    void         draw(const QString& name, quint64 leaf, const QList<Mark>& marks, const QString& merge = {});
    void         draft(quint64 leaf, const QList<Mark>& marks); // shown, but not yet done
    void         endDraft();
    Press::Order order(quint64 leaf) const;                    // to be drawn as it is now
    WordsPtr     readOf(quint64 leaf) const { return m_read.value(leaf); } // what was read from its picture, if it was
    WordsPtr     words(quint64 leaf) const;                    // in the space of the marks; none: not known yet
    static WordsPtr wordsOf(const Leaf& leaf);                 // may take a moment: for threads
    quint64      nextMark() { return ++m_ids; }
    static quint64 fresh();                                    // a number for a change
    static Binder::Order bound(const State& state, const QList<int>& which, bool flat, const Work::Watch& watch); // for threads: it sees only the state it is given
    SourcePtr    main() const { return m_main; }

    // ---- for the window ----
    Q_INVOKABLE void         undo();
    Q_INVOKABLE void         redo();
    Q_INVOKABLE QVariantMap  leafFacts(double leaf) const;     // seen size, units, what it is
    Q_INVOKABLE QVariantList sizes() const;                    // [w, h, w, h, ...] of all leaves, for the layout
    Q_INVOKABLE double       leafAt(int index) const { return index >= 0 && index < count() ? double(m_now.leaves[index].id) : 0; }
    Q_INVOKABLE int          indexOf(double leaf) const { return at(quint64(leaf)); }
    Q_INVOKABLE double       revOf(double leaf) const { const auto* l = this->leaf(quint64(leaf)); return l ? double(l->rev) : 0; }
    Q_INVOKABLE QString      labelOf(int index) const;
    Q_INVOKABLE int          pageNamed(const QString& label) const; // "iv", "12": -1 if there is none

    Q_INVOKABLE void turn(const QVariantList& leaves, int quarters);
    Q_INVOKABLE void mirror(const QVariantList& leaves, bool upsideDown);
    Q_INVOKABLE void remove(const QVariantList& leaves);
    Q_INVOKABLE void duplicate(const QVariantList& leaves);
    Q_INVOKABLE void move(const QVariantList& leaves, int to);
    Q_INVOKABLE void insertBlank(int at);
    Q_INVOKABLE void insertFiles(int at, const QVariantList& urls);
    Q_INVOKABLE void insertFrom(Folio* other, const QVariantList& leaves, int at, bool take);
    void             insert(int at, const QList<Loaded>& what, const QString& name);
    Q_INVOKABLE void crop(const QVariantList& leaves, const QRectF& area); // of a page, as it is seen; empty: all of it again
    Q_INVOKABLE void apply(const QVariantList& leaves, const QString& what, const QVariantMap& how, const QString& merge = {}); // to pictures
    Q_INVOKABLE void preview(double leaf, const QVariantMap& light); // sliders that move; empty: over
    Q_INVOKABLE void forget(const QVariantList& leaves, int what);
    Q_INVOKABLE void setPrints(const QVariantMap& prints);
    Q_INVOKABLE void setFacts(const QVariantMap& facts);
    Q_INVOKABLE void setLock(const QVariantMap& lock);         // { open, owner, print, copy, change }, or empty: none
    Q_INVOKABLE void setField(double leaf, int id, const QVariant& value);
    Q_INVOKABLE void removeNote(double leaf, const QString& ref);
    Q_INVOKABLE double adopt(double leaf, const QString& ref); // a note of another program becomes a mark: its number
    Q_INVOKABLE void redact(const QString& what, const QVariantMap& rules); // all places where it is written

    Q_INVOKABLE QVariantList links(double leaf) const;
    Q_INVOKABLE QVariantList fields(double leaf) const;
    Q_INVOKABLE QVariantMap  target(int page, double y) const; // of a link or a heading: { index, y }
    Q_INVOKABLE QString      textOf(const QVariantList& leaves) const;
    Q_INVOKABLE void         read(const QVariantList& leaves, bool keep); // words from pictures; keep: into the file, so that others can search it too
    Q_INVOKABLE bool         canRead(double leaf) const;       // there is no text yet, and something that could be read
    Q_INVOKABLE void         inspect(double leaf);             // answers with inspected()
    Q_INVOKABLE void         weigh(double leaf, const QVariantMap& light = {}); // counts its brightness beside the window; answers with `weighed`
    Q_INVOKABLE void         warm(int index, double scale) const; // the next picture is read before one goes there
    Q_INVOKABLE QVariantMap  levels(double leaf) const;        // automatic
    Q_INVOKABLE QVariantMap  colourAt(double leaf, double x, double y) const;
    Q_INVOKABLE QVariantList marksOf(double leaf) const;
    Q_INVOKABLE QVariantMap  attached() const;

    Q_INVOKABLE bool canSave() const;                          // in the format that it has
    Q_INVOKABLE void save();
    Q_INVOKABLE void saveAs(const QUrl& to);
    Q_INVOKABLE void exportTo(const QUrl& to, const QVariantMap& how); // { format, quality, dpi, width, leaves, flat, clean, squeeze }
    Q_INVOKABLE void split(const QUrl& folder, const QVariantList& parts); // [{ from, to, name }]: a PDF of each
    Q_INVOKABLE void estimate(const QVariantMap& how);         // answers with estimated()
    Q_INVOKABLE void toOriginal();
    Q_INVOKABLE bool hasOriginal() const;
    Q_INVOKABLE void reload();                                 // another program changed the file
    Q_INVOKABLE void    watch(bool on);                        // tells with stirred() when something happens to the file
    Q_INVOKABLE QString look();                                // has it? "", "changed", "gone"
    Q_INVOKABLE bool hasSeals() const;                         // redactions that saving will make final
    static QByteArray written(const State& state, const QList<int>& which, const QVariantMap& how, Work::Watch& watch); // a PDF of these leaves
    QList<Leaf>      take(const QVariantList& leaves) const;

  signals:
    void weighed(double leaf, const QVariantMap& hill, const QVariantMap& levels);
    void changed();
    void stirred();
    void laid();                                               // other leaves, or other sizes
    void currentChanged();
    void redraw(quint64 leaf);                                 // a draft moved
    void said(const QString& title, const QString& text);      // something that people should know
    void saved(const QString& path);
    void exported(const QStringList& paths);
    void estimated(double bytes, const QSizeF& size, const QString& trouble);
    void inspected(double leaf, const QVariantMap& facts);
    void wordsRead(double leaf);

  private:
    void adopt(State next);                                    // becomes what is now, with all that follows from it
    void replace(const QList<Loaded>& files);
    QList<int> rows(const QVariantList& leaves) const;
    static QImage     drawn(const Leaf& leaf, int index, const State& state, double scale, const Work::Watch& watch);
    static QByteArray turnedOnly(const Leaf& l, const State& state, const QByteArray& original);
    static QByteArray coded(const Leaf& leaf, int index, const State& state, const QVariantMap& how, const Work::Watch& watch, QSize* size);

    QString                           m_kind;
    SourcePtr                         m_main;                  // of a PDF: the file that is saved
    QString                           m_path;
    std::shared_ptr<Originals>        m_originals;
    State                             m_now;
    QList<std::pair<QString, State>>  m_past, m_ahead;
    QString                           m_merge;
    QElapsedTimer                     m_fresh;
    quint64                           m_savedVersion = 0;
    QHash<quint64, quint64>           m_savedRevs;             // of pictures: each has its own file
    int                               m_current = 0, m_version = 0;
    quint64                           m_draftLeaf = 0;
    QList<Mark>                       m_draft;
    std::optional<Step>               m_live;
    quint64                           m_liveLeaf = 0;
    bool                              m_weighing = false;
    std::function<void()>             m_weighNext;
    std::unique_ptr<QFileSystemWatcher> m_eye;
    QHash<quint64, WordsPtr>          m_read;                  // by the leaf: what was read from pictures, but is not part of the document
    Work                              m_work, m_reader, m_sizer, m_inspector;
    QVariantMap                       m_nextSize;
    double                            m_nextInspected = 0;
    Finder                            m_finder;
    static std::atomic<quint64>       m_ids;
};
