#include "Finder.hpp"
#include "Folio.hpp"

#include <QCoreApplication>
#include <QPointer>
#include <QThreadPool>

Finder::Finder(Folio* folio) : QAbstractListModel(folio), m_folio(folio) {}
Finder::~Finder() {
    if (m_stop)
        *m_stop = true;
}
QHash<int, QByteArray> Finder::roleNames() const { return {{LeafRole, "leaf"}, {IndexRole, "at"}, {BeforeRole, "before"}, {TextRole, "text"}, {AfterRole, "after"}, {LabelRole, "label"}}; }
QVariant Finder::data(const QModelIndex& i, int role) const {
    if (i.row() < 0 || i.row() >= count())
        return {};
    const auto& h = m_hits[i.row()];
    switch (role) {
        case LeafRole: return double(h.leaf);
        case IndexRole: return h.index;
        case BeforeRole: return h.before;
        case TextRole: return h.text;
        case AfterRole: return h.after;
        case LabelRole: return m_folio->data(m_folio->index(h.index), Folio::LabelRole);
        default: return {};
    }
}
void Finder::again() {
    if (!m_text.isEmpty())
        search(m_text, m_rules);
}
void Finder::search(const QString& text, const QVariantMap& rules) {
    if (m_stop)
        *m_stop = true;
    m_stop    = std::make_shared<std::atomic<bool>>(false);
    m_text    = text;
    m_rules   = rules;
    beginResetModel();
    m_hits.clear();
    endResetModel();
    m_current = -1;
    m_running = !text.trimmed().isEmpty();
    emit changed();
    emit currentChanged();
    if (!m_running)
        return;
    // Pages from the one that is looked at on: its hits are there first.
    struct Page { quint64 id; int index; PdfPtr pdf; int page; WordsPtr words; };
    QList<Page> pages;
    const auto& leaves = m_folio->state().leaves;
    for (int i = 0; i < leaves.size(); ++i) {
        const auto& l = leaves[i];
        pages << Page{l.id, i, l.source ? l.source->pdf : nullptr, l.page, l.read ? l.read : m_folio->readOf(l.id)};
    }
    const QPointer<Finder> self(this);
    const Words::Rules     r{rules["case"].toBool(), rules["accents"].toBool(), rules["words"].toBool()};
    QThreadPool::globalInstance()->start([self, stop = m_stop, pages, text, r] {
        QList<Hit> found;
        int        all = 0;
        const auto hand = [&](bool over) {
            QMetaObject::invokeMethod(qApp, [self, stop, found, over] {
                if (!self || *stop)
                    return;
                if (!found.isEmpty()) {
                    self->beginInsertRows({}, self->count(), self->count() + int(found.size()) - 1);
                    self->m_hits += found;
                    self->endInsertRows();
                }
                if (over) self->m_running = false;
                emit self->changed();
                if (self->m_current < 0 && self->count()) {    // the first one from here on
                    int first = 0;
                    while (first < self->count() - 1 && self->m_hits[first].index < self->m_folio->current()) ++first;
                    if (over || self->m_hits[first].index >= self->m_folio->current()) self->setCurrent(first);
                }
            });
            found.clear();
        };
        for (const auto& p : pages) {
            if (*stop)
                return;
            auto own = p.pdf ? p.pdf->text(p.page) : QString();
            if (own.isEmpty() && p.words) own = p.words->text();
            const auto hits = Words::search(own, text, r);
            for (const auto& h : hits) found << Hit{p.id, p.index, h.from, h.count, h.before, h.text, h.after};
            all += int(hits.size());
            if (found.size() > 100) hand(false);
            if (all > 20000) break;
        }
        hand(true);
    });
}
void Finder::setCurrent(int i) {
    i = count() ? std::clamp(i, 0, count() - 1) : -1;
    if (std::exchange(m_current, i) != i)
        emit currentChanged();
}
void Finder::step(int by) {
    if (count())
        setCurrent(((m_current + by) % count() + count()) % count());
}
QVariantList Finder::marks(double leaf) const {
    QVariantList all;
    const auto   w = m_folio->words(quint64(leaf));
    const auto*  l = m_folio->leaf(quint64(leaf));
    if (!w || !l || m_text.isEmpty())
        return all;
    const auto way = l->shown();
    for (int i = 0; i < count(); ++i)
        if (m_hits[i].leaf == quint64(leaf))
            for (const auto& q : w->marks(m_hits[i].from, m_hits[i].from + m_hits[i].count)) {
                const auto r = way.mapRect(q);
                all << QVariantMap{{"x", r.x()}, {"y", r.y()}, {"width", r.width()}, {"height", r.height()}, {"now", i == m_current}};
            }
    return all;
}
QVariantMap Finder::place() const {
    if (m_current < 0 || m_current >= count())
        return {{"index", -1}};
    const auto& h = m_hits[m_current];
    const auto  w = m_folio->words(h.leaf);
    const auto* l = m_folio->leaf(h.leaf);
    if (!w || !l)
        return {{"index", -1}};
    const auto all = w->marks(h.from, h.from + h.count);
    const auto r   = all.isEmpty() ? QRectF() : l->shown().mapRect(all[0]);
    return {{"index", m_folio->at(h.leaf)}, {"x", r.x()}, {"y", r.y()}, {"width", r.width()}, {"height", r.height()}};
}
