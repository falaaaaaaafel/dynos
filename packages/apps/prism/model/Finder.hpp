// Searches a whole document, page after page, beside the window.
#pragma once
#include "Leaf.hpp"

#include <QAbstractListModel>

class Folio;

class Finder : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(bool running READ running NOTIFY changed)

  public:
    struct Hit { quint64 leaf; int index, from, count; QString before, text, after; };
    enum Role { LeafRole = Qt::UserRole + 1, IndexRole, BeforeRole, TextRole, AfterRole, LabelRole };
    explicit Finder(Folio* folio);
    ~Finder() override;
    int                    rowCount(const QModelIndex& = {}) const override { return int(m_hits.size()); }
    QVariant               data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString text() const { return m_text; }
    int     count() const { return int(m_hits.size()); }
    int     current() const { return m_current; }
    void    setCurrent(int i);
    bool    running() const { return m_running; }
    const QList<Hit>& hits() const { return m_hits; }

    Q_INVOKABLE void search(const QString& text, const QVariantMap& rules = {}); // { case, accents, words }
    Q_INVOKABLE void clear() { search({}); }
    Q_INVOKABLE void step(int by);                             // round and round
    Q_INVOKABLE QVariantList marks(double leaf) const;         // [{ x, y, width, height, now }] as they are seen
    Q_INVOKABLE QVariantMap  place() const;                    // of the one that is chosen: { index, x, y, width, height }
    void again();                                              // the pages are others now

  signals:
    void changed();
    void currentChanged();

  private:
    Folio*                             m_folio;
    QString                            m_text;
    QVariantMap                        m_rules;
    QList<Hit>                         m_hits;
    int                                m_current = -1;
    bool                               m_running = false;
    std::shared_ptr<std::atomic<bool>> m_stop;
};
