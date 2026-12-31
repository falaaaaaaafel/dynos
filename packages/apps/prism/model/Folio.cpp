#include "Folio.hpp"
#include <QCoreApplication>
#include "core/Develop.hpp"
#include "core/Draw.hpp"
#include "core/Lossless.hpp"
#include "core/Reader.hpp"

#include <QFileInfo>
#include <QGuiApplication>
#include <QJSValue>
#include <algorithm>
#include <cmath>

std::atomic<quint64> Folio::m_ids = 0;
using namespace Qt::StringLiterals;
namespace {
    std::atomic<quint64> serial = 0;
    void    touch(Leaf& l) { l.rev = ++serial; }
    QString counted(int n, const char* one, const char* many) { return n == 1 ? QString::fromLatin1(one) : QStringLiteral("%1 ").arg(n) + QString::fromLatin1(many); }
    QVariantMap rect(const QRectF& r) { return {{"x", r.x()}, {"y", r.y()}, {"width", r.width()}, {"height", r.height()}}; }
}

Folio::Folio(QList<Loaded> files, std::shared_ptr<Originals> originals, QObject* parent) : QAbstractListModel(parent), m_originals(std::move(originals)), m_finder(this) {
    m_kind = files.isEmpty() ? "pdf" : files[0].kind;
    replace(files);
}
Folio::~Folio() = default;
quint64 Folio::fresh() { return ++serial; }

void Folio::replace(const QList<Loaded>& files) {
    beginResetModel();
    m_now = {};
    m_main.reset();
    m_past.clear();
    m_ahead.clear();
    m_draft.clear();
    m_draftLeaf = m_liveLeaf = 0;
    m_live.reset();
    m_read.clear();
    m_savedRevs.clear();
    for (const auto& f : files) {
        m_now.leaves += f.leaves;
        if (m_kind == "pdf" && !m_main) m_main = f.source;
        if (m_kind == "pdf") {
            m_main = files[0].source;
            m_path = files[0].path;
        }
    }
    for (auto& l : m_now.leaves) {
        if (!l.id) l.id = ++m_ids;
        for (auto& m : l.marks) if (!m.id) m.id = ++m_ids;
        touch(l);
        m_savedRevs[l.id] = l.rev;
    }
    if (m_main && m_main->pdf) {
        const auto& f   = m_main->pdf->facts();
        m_now.title     = f.title;
        m_now.author    = f.author;
        m_now.subject   = f.subject;
        m_now.keywords  = f.keywords;
    }
    m_now.main     = m_main;
    m_now.version  = ++serial;
    m_savedVersion = m_path.isEmpty() && m_kind == "pdf" ? 0 : m_now.version; // a new one is not saved yet
    m_current      = std::clamp(m_current, 0, std::max(0, count() - 1));
    endResetModel();
    ++m_version;
    emit laid();
    emit currentChanged();
    emit changed();
    m_finder.again();
}

// ---- rows ---------------------------------------------------------------------------------------------------------------------------
int Folio::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }
QHash<int, QByteArray> Folio::roleNames() const {
    return {{LeafRole, "leaf"}, {WideRole, "wide"}, {HighRole, "high"}, {RevRole, "rev"}, {LabelRole, "label"}, {NameRole, "name"}, {DirtyRole, "changed"}, {MarksRole, "marks"}, {PathRole, "path"}, {MovingRole, "moving"}, {ClearRole, "clear"}};
}
QVariant Folio::data(const QModelIndex& index, int role) const {
    const int i = index.row();
    if (i < 0 || i >= count())
        return {};
    const auto& l = m_now.leaves[i];
    switch (role) {
        case LeafRole: return double(l.id);
        case WideRole: return l.seen().width();
        case HighRole: return l.seen().height();
        case RevRole: return double(l.rev);
        case LabelRole: return pictures() ? l.source->name : QString::number(i + 1);
        case NameRole: return l.source ? (l.source->pdf ? l.source->pdf->label(l.page) : l.source->name) : QString();
        case DirtyRole: return pictures() && m_savedRevs.value(l.id) != l.rev;
        case MarksRole: return int(l.marks.size());
        case PathRole: return l.source ? l.source->path : QString();
        case MovingRole: return l.picture() && l.source->info.moving && l.recipe.empty();
        case ClearRole: return l.picture() && l.source->info.clear;
        default: return {};
    }
}

const Leaf* Folio::leaf(quint64 id) const {
    const int i = at(id);
    return i < 0 ? nullptr : &m_now.leaves[i];
}
int Folio::at(quint64 id) const {
    if (m_current < count() && m_current >= 0 && m_now.leaves[m_current].id == id)
        return m_current;
    for (int i = 0; i < count(); ++i)
        if (m_now.leaves[i].id == id)
            return i;
    return -1;
}
Leaf Folio::seen(quint64 id) const {
    const auto* l = leaf(id);
    if (!l)
        return {};
    auto now = *l;
    if (m_draftLeaf == id)
        now.marks = m_draft;
    return now;
}
Press::Order Folio::order(quint64 id) const {
    Press::Order o;
    o.leaf = seen(id);
    if (m_now.prints.any())
        o.prints = m_now.prints.on(o.leaf.seen(), at(id), count());
    if (m_liveLeaf == id)
        o.live = m_live;
    return o;
}
QList<int> Folio::rows(const QVariantList& leaves) const {
    QSet<quint64> ids;
    for (const auto& v : leaves) ids << quint64(v.toDouble());
    QList<int> all;
    for (int i = 0; i < count(); ++i)
        if (ids.contains(m_now.leaves[i].id)) all << i;
    return all;
}
QList<Leaf> Folio::take(const QVariantList& leaves) const {
    QList<Leaf> all;
    for (const int i : rows(leaves)) all << m_now.leaves[i];
    return all;
}
void Folio::setCurrent(int i) {
    i = std::clamp(i, 0, std::max(0, count() - 1));
    if (std::exchange(m_current, i) == i)
        return;
    emit currentChanged();
    if (pictures())
        emit changed();                                        // its name is the title
}

// ---- what is and what was ----------------------------------------------------------------------------------------------------------------
void Folio::change(const QString& name, const std::function<void(State&)>& how, const QString& merge) {
    State next = m_now;
    how(next);
    next.version = ++serial;
    const bool joins = !merge.isEmpty() && merge == m_merge && m_fresh.isValid() && m_fresh.elapsed() < 2000 && !m_past.isEmpty() && m_past.last().first == name;
    if (!joins)
        m_past << std::pair{name, m_now};
    if (m_past.size() > 200)
        m_past.removeFirst();
    m_ahead.clear();
    m_merge = merge;
    m_fresh.restart();
    adopt(std::move(next));
}
void Folio::undo() {
    if (m_past.isEmpty())
        return;
    auto [name, was] = m_past.takeLast();
    m_ahead << std::pair{name, m_now};
    m_merge.clear();
    adopt(std::move(was));
}
void Folio::redo() {
    if (m_ahead.isEmpty())
        return;
    auto [name, next] = m_ahead.takeLast();
    m_past << std::pair{name, m_now};
    m_merge.clear();
    adopt(std::move(next));
}

void Folio::adopt(State next) {
    m_draftLeaf = 0;
    m_draft.clear();
    m_live.reset();
    m_liveLeaf = 0;
    if (next.fields != m_now.fields) {
        QSet<Source*> all;
        for (const auto& l : m_now.leaves) if (l.source) all << l.source.get();
        for (const auto& l : next.leaves) if (l.source) all << l.source.get();
        for (auto* s : all)
            if (s->pdf) s->pdf->restore(next.fields.value(s));
    }
    // From the old rows to the new ones step by step, so that a list on the screen can show what moved.
    bool        other  = m_now.leaves.size() != next.leaves.size(), sizes = false;
    const auto  was    = m_now.leaves;
    const auto  keepId = quint64(currentLeaf());
    auto        leaves = next.leaves;
    next.leaves        = m_now.leaves;
    const bool prints  = !(next.prints == m_now.prints);
    m_now              = std::move(next);
    auto& now          = m_now.leaves;
    QSet<quint64> stay;
    for (const auto& l : leaves) stay << l.id;
    for (int i = count() - 1; i >= 0; --i)
        if (!stay.contains(now[i].id)) {
            beginRemoveRows({}, i, i);
            now.removeAt(i);
            endRemoveRows();
            other = true;
        }
    for (int i = 0; i < leaves.size(); ++i) {
        if (i < now.size() && now[i].id == leaves[i].id)
            continue;
        other  = true;
        int at = -1;
        for (int k = i + 1; k < now.size() && at < 0; ++k)
            if (now[k].id == leaves[i].id) at = k;
        if (at < 0) {
            beginInsertRows({}, i, i);
            now.insert(i, leaves[i]);
            endInsertRows();
        } else {
            beginMoveRows({}, at, at, {}, i);
            now.move(at, i);
            endMoveRows();
        }
    }
    for (int i = 0; i < leaves.size(); ++i)
        if (now[i].rev != leaves[i].rev) {
            sizes |= now[i].seen() != leaves[i].seen();
            now[i] = leaves[i];
            emit dataChanged(index(i), index(i));
        }
    if ((other || prints) && count())
        emit dataChanged(index(0), index(count() - 1));        // their numbers
    if (other) {
        const int i = at(keepId);
        m_current   = i >= 0 ? i : std::clamp(m_current, 0, std::max(0, count() - 1));
        emit currentChanged();
    }
    ++m_version;
    if (other || sizes)
        emit laid();
    emit changed();
    if (other || sizes)
        m_finder.again();
}

bool Folio::dirty() const {
    if (!pictures())
        return m_now.version != m_savedVersion;
    return std::any_of(m_now.leaves.begin(), m_now.leaves.end(), [&](const Leaf& l) { return m_savedRevs.value(l.id) != l.rev; });
}

void Folio::draw(const QString& name, quint64 id, const QList<Mark>& marks, const QString& merge) {
    const int i = at(id);
    if (i < 0)
        return;
    change(name, [&](State& s) { s.leaves[i].marks = marks; touch(s.leaves[i]); }, merge);
}
void Folio::draft(quint64 id, const QList<Mark>& marks) {
    m_draftLeaf = id;
    m_draft     = marks;
    emit redraw(id);
}
void Folio::endDraft() {
    if (const auto was = std::exchange(m_draftLeaf, 0)) {
        m_draft.clear();
        emit redraw(was);
    }
}
void Folio::preview(double leaf, const QVariantMap& light) {
    m_liveLeaf = quint64(leaf);
    // The sliders that were set before are part of the picture already: what is shown is the picture without them, and the new ones.
    m_live     = light.isEmpty() ? std::nullopt : std::optional(Step{"light", light});
    emit redraw(m_liveLeaf);
}

// ---- what one sees of it -----------------------------------------------------------------------------------------------------------------------
QString Folio::path() const { return !pictures() ? m_path : m_current < count() && m_now.leaves[m_current].source ? m_now.leaves[m_current].source->path : QString(); }
QString Folio::title() const {
    if (pictures())
        return m_current < count() ? m_now.leaves[m_current].source->name : QString();
    return !m_path.isEmpty() ? QFileInfo(m_path).fileName() : m_main && !m_main->name.isEmpty() ? m_main->name : QStringLiteral("Untitled");
}
QVariantMap Folio::facts() const {
    QVariantMap m{{"title", m_now.title}, {"author", m_now.author}, {"subject", m_now.subject}, {"keywords", m_now.keywords}, {"mayPrint", true}, {"mayCopy", true}, {"mayChange", true}, {"mayNote", true}, {"mayFill", true}, {"mayAssemble", true},
                  {"form", false}, {"signed", false}, {"locked", m_now.locking == Binder::Order::Set}, {"forgets", m_now.forgets}, {"attachments", false}, {"xfa", false}};
    if (m_main && m_main->pdf) {
        const auto& f = m_main->pdf->facts();
        m["mayPrint"]    = f.print;
        m["mayCopy"]     = f.copy;
        m["mayChange"]   = f.change;
        m["mayNote"]     = f.notes;
        m["mayFill"]     = f.fill;
        m["mayAssemble"] = f.assemble;
        m["form"]        = f.form;
        m["xfa"]         = f.xfa;
        m["signed"]      = f.signed_;
        m["attachments"] = f.attachments;
        if (m_now.locking == Binder::Order::Keep)
            m["locked"] = f.encrypted;
    }
    return m;
}
QVariantMap Folio::prints() const {
    const auto& p = m_now.prints;
    return {{"numbers", p.numbers}, {"place", p.place}, {"form", p.form}, {"first", p.first}, {"skip", p.skip}, {"size", p.size}, {"water", p.water}, {"colour", p.colour}, {"strength", p.strength}, {"turn", p.turn}, {"waterSize", p.waterSize}};
}
void Folio::setPrints(const QVariantMap& m) {
    Prints p;
    p.numbers   = m["numbers"].toBool();
    p.place     = m.value("place", p.place).toString();
    p.form      = m.value("form", p.form).toString();
    p.first     = m.value("first", 1).toInt();
    p.skip      = std::max(0, m["skip"].toInt());
    p.size      = std::clamp(m.value("size", 10).toDouble(), 4., 72.);
    p.water     = m["water"].toString();
    p.colour    = m.contains("colour") ? m["colour"].value<QColor>() : p.colour;
    p.strength  = std::clamp(m.value("strength", 0.25).toDouble(), 0.03, 1.);
    p.turn      = m.value("turn", -45).toDouble();
    p.waterSize = std::max(0., m["waterSize"].toDouble());
    if (p == m_now.prints)
        return;
    change(p.water != m_now.prints.water ? "Watermark" : "Page Numbers", [&](State& s) { s.prints = p; for (auto& l : s.leaves) touch(l); });
}
void Folio::setFacts(const QVariantMap& m) {
    change("Document Properties", [&](State& s) {
        s.tells    = true;
        s.forgets  = m.value("forgets", s.forgets).toBool();
        s.title    = m.value("title", s.title).toString();
        s.author   = m.value("author", s.author).toString();
        s.subject  = m.value("subject", s.subject).toString();
        s.keywords = m.value("keywords", s.keywords).toString();
    });
}
void Folio::setLock(const QVariantMap& m) {
    change(m.isEmpty() ? "Remove Password" : "Password", [&](State& s) {
        s.locking = m.isEmpty() ? Binder::Order::Remove : Binder::Order::Set;
        s.lock    = {!m.isEmpty(), m["open"].toString(), m["owner"].toString(), m.value("print", true).toBool(), m.value("copy", true).toBool(), m.value("change", true).toBool()};
    });
}

QVariantList Folio::outline() const {
    QVariantList all;
    if (!m_main || !m_main->pdf)
        return all;
    QHash<int, int> places;                                    // where its pages are now
    for (int i = 0; i < count(); ++i)
        if (const auto& l = m_now.leaves[i]; l.source == m_main && !places.contains(l.page)) places[l.page] = i;
    for (const auto& h : m_main->pdf->outline())
        if (h.page < 0 || places.contains(h.page))
            all << QVariantMap{{"title", h.title}, {"index", places.value(h.page, -1)}, {"y", h.y}, {"depth", h.depth}, {"open", h.open}, {"label", h.page < 0 ? QString() : QString::number(places.value(h.page) + 1)}};
    return all;
}
QVariantMap Folio::target(int page, double y) const {
    for (int i = 0; i < count(); ++i)
        if (const auto& l = m_now.leaves[i]; l.source == m_main && l.page == page)
            return {{"index", i}, {"y", l.shown().map(QPointF(l.crop.x(), y)).y()}};
    return {{"index", -1}, {"y", 0}};
}

QVariantList Folio::notes() const {
    QVariantList all;
    for (int i = 0; i < count(); ++i) {
        const auto&  l   = m_now.leaves[i];
        const auto   way = l.shown();
        QVariantList here;
        const auto   say = [&](const QString& kind, const QString& title, QString text, const QColor& c, const QRectF& box, const QString& author, const QDateTime& when, double mark, const QString& ref) {
            here << QVariantMap{{"leaf", double(l.id)}, {"index", i}, {"kind", kind}, {"title", title}, {"text", text.simplified()}, {"colour", c}, {"y", way.mapRect(box).y()}, {"box", rect(way.mapRect(box))}, {"author", author}, {"when", when}, {"mark", mark}, {"ref", ref}};
        };
        for (const auto& m : l.marks) {
            auto text = m.text;
            if (Mark::onWords(m.kind) && text.isEmpty())       // what it is on says more than its kind
                if (const auto w = words(l.id); w && !w->empty()) {
                    QStringList parts;
                    for (const auto& r : m.rects) parts << w->inside(r.adjusted(1, r.height() * 0.3, -1, -r.height() * 0.3));
                    text = parts.join(' ');
                }
            say(Mark::name(m.kind), Mark::title(m.kind), text, m.line, m.bounds(), m.author, m.when, double(m.id), {});
        }
        if (l.source && l.source->pdf)
            for (const auto& n : l.source->notes)
                if (n.page == l.page && !n.ours && !l.gone.contains(n.ref))
                    say("foreign", n.kind == "FreeText" ? "Text" : n.kind == "StrikeOut" ? "Strikethrough" : n.kind, n.text, n.colour.isValid() ? n.colour : QColor("#8e8e93"), n.box, n.author, n.when, 0, n.ref);
        std::stable_sort(here.begin(), here.end(), [](const QVariant& a, const QVariant& b) { return a.toMap()["y"].toDouble() < b.toMap()["y"].toDouble(); });
        all += here;
    }
    return all;
}
void Folio::removeNote(double id, const QString& ref) {
    const int i = at(quint64(id));
    if (i < 0)
        return;
    for (const auto& n : m_now.leaves[i].source->notes)
        if (n.ref == ref)
            return change("Delete Note", [&](State& s) { s.leaves[i].gone << ref; s.leaves[i].goneAt << n.box; touch(s.leaves[i]); });
}
double Folio::adopt(double id, const QString& ref) {
    const int i = at(quint64(id));
    if (i < 0 || !m_now.leaves[i].source)
        return 0;
    for (const auto& n : m_now.leaves[i].source->notes)
        if (n.ref == ref && n.mark && !m_now.leaves[i].gone.contains(ref)) {
            auto m = *n.mark;
            m.id   = nextMark();
            change("Edit Note", [&](State& s) { s.leaves[i].gone << ref; s.leaves[i].goneAt << n.box; s.leaves[i].marks.prepend(m); touch(s.leaves[i]); });
            return double(m.id);
        }
    return 0;
}

QString Folio::labelOf(int i) const {                          // as printed in the book, if that is another number
    if (i < 0 || i >= count())
        return {};
    const auto& l = m_now.leaves[i];
    return !pictures() && l.source && l.source->pdf ? l.source->pdf->label(l.page) : QString::number(i + 1);
}
QVariantMap Folio::leafFacts(double id) const {
    const auto* l = leaf(quint64(id));
    if (!l)
        return {};
    const auto s = l->seen();
    return {{"wide", s.width()}, {"high", s.height()}, {"picture", l->picture()}, {"dpi", l->picture() ? l->source->info.dpi : 72}, {"moving", l->picture() && l->source->info.moving && l->recipe.empty()}, {"clear", l->picture() && (l->source->info.clear || std::any_of(l->recipe.steps.begin(), l->recipe.steps.end(), [](const Step& s) { return s.what == "erase" || s.what == "ground" || s.what == "cut"; }))}, {"vector", l->picture() && l->source->info.vector},
            {"name", l->source ? l->source->name : QString()}, {"cropped", !l->crop.isEmpty()}, {"turn", l->turn}, {"light", l->recipe.empty() || l->recipe.steps.last().what != "light" ? QVariantMap() : l->recipe.steps.last().how}, {"steps", int(l->recipe.steps.size())}, {"forget", l->forget}};
}
QVariantList Folio::sizes() const {
    QVariantList all;
    all.reserve(count() * 2);
    for (const auto& l : m_now.leaves) { const auto s = l.seen(); all << s.width() << s.height(); }
    return all;
}
int Folio::pageNamed(const QString& given) const {
    const auto label = given.trimmed();
    if (m_main && m_main->pdf)
        for (int i = 0; i < count(); ++i)
            if (const auto& l = m_now.leaves[i]; l.source && l.source->pdf && !label.isEmpty() && l.source->pdf->label(l.page).compare(label, Qt::CaseInsensitive) == 0 && l.source->pdf->label(l.page) != QString::number(l.page + 1))
                return i;
    bool      number = false;
    const int n      = label.toInt(&number);
    return number && n >= 1 && n <= count() ? n - 1 : -1;
}

// ---- pages ------------------------------------------------------------------------------------------------------------------------------------------
void Folio::turn(const QVariantList& leaves, int quarters) {
    const auto all = rows(leaves);
    if (all.isEmpty())
        return;
    if (pictures())
        return apply(leaves, "turn", {{"quarters", ((quarters % 4) + 4) % 4}});
    change(pictures() ? "Rotate" : all.size() == 1 ? "Rotate Page" : "Rotate Pages", [&](State& s) { for (const int i : all) { s.leaves[i].turn = ((s.leaves[i].turn + quarters) % 4 + 4) % 4; touch(s.leaves[i]); } });
}
void Folio::mirror(const QVariantList& leaves, bool upsideDown) { apply(leaves, "mirror", {{"upsideDown", upsideDown}}); }
void Folio::remove(const QVariantList& leaves) {
    const auto all = rows(leaves);
    if (all.isEmpty() || (!pictures() && all.size() == count())) {
        if (!all.isEmpty())
            emit said("A document must have at least one page.", {});
        return;
    }
    change(pictures() ? "Remove from Window" : all.size() == 1 ? "Delete Page" : "Delete Pages", [&](State& s) { for (auto i = all.size() - 1; i >= 0; --i) s.leaves.removeAt(all[i]); });
}
void Folio::duplicate(const QVariantList& leaves) {
    const auto all = rows(leaves);
    if (all.isEmpty())
        return;
    try {
        QList<Leaf> more;
        for (const int i : all) {
            auto l = m_now.leaves[i];
            l.id   = ++m_ids;
            for (auto& m : l.marks) m.id = nextMark();
            if (l.picture()) {                                 // a file of its own, once it is saved
                auto s  = std::make_shared<Source>();
                s->name = QFileInfo(l.source->name).completeBaseName() + " copy." + QFileInfo(l.source->name).suffix();
                s->info = l.source->info;
                s->hold(l.source->bytes());
                l.source = s;
            }
            touch(l);
            more << l;
        }
        change(all.size() == 1 ? "Duplicate" : "Duplicate Pages", [&](State& s) { for (qsizetype k = 0; k < more.size(); ++k) s.leaves.insert(all.last() + 1 + k, more[k]); });
        setCurrent(all.last() + 1);
    } catch (const Trouble& t) {
        emit said("The image could not be duplicated.", t.text);
    }
}
void Folio::move(const QVariantList& leaves, int to) {
    const auto all = rows(leaves);
    if (all.isEmpty())
        return;
    QList<Leaf> order, taken;
    for (int i = 0; i < count(); ++i) {
        if (i == to) order << Leaf();                          // a mark for the place
        all.contains(i) ? taken << m_now.leaves[i] : order << m_now.leaves[i];
    }
    if (to >= count()) order << Leaf();
    qsizetype at = 0;
    while (order[at].id) ++at;
    order.removeAt(at);
    for (qsizetype k = 0; k < taken.size(); ++k) order.insert(at + k, taken[k]);
    bool same = true;
    for (int i = 0; i < count(); ++i) same &= order[i].id == m_now.leaves[i].id;
    if (!same)
        change(all.size() == 1 ? "Move Page" : "Move Pages", [&](State& s) { s.leaves = order; });
}
Leaf Folio::leafOf(const SourcePtr& source, int page) {
    Leaf l;
    l.source = source;
    l.page   = page;
    if (source->pdf) {
        l.size = source->pdf->size(page);
        for (const auto& n : source->notes)
            if (n.page == page && n.ours) {                    // what was drawn here before can be changed again
                l.marks << *n.mark;
                l.gone << n.ref;
                l.goneAt << n.box;
            }
    } else
        l.size = source->info.size;
    return l;
}
void Folio::insertBlank(int at) {
    Leaf l;
    l.id   = ++m_ids;
    l.size = count() ? m_now.leaves[std::clamp(at - 1, 0, count() - 1)].seen() : QSizeF(595, 842);
    touch(l);
    at = std::clamp(at, 0, count());
    change("Insert Page", [&](State& s) { s.leaves.insert(at, l); });
    setCurrent(at);
}
void Folio::insert(int at, const QList<Loaded>& what, const QString& name) {
    QList<Leaf> more;
    for (const auto& w : what)
        for (auto l : w.leaves) {
            l.id = ++m_ids;
            for (auto& m : l.marks) m.id = nextMark();
            touch(l);
            if (pictures())
                m_savedRevs[l.id] = l.source->path.isEmpty() ? 0 : l.rev;
            more << l;
        }
    if (more.isEmpty())
        return;
    at = std::clamp(at, 0, count());
    change(name, [&](State& s) { for (qsizetype i = 0; i < more.size(); ++i) s.leaves.insert(at + i, more[i]); });
    setCurrent(at);
}
void Folio::insertFrom(Folio* other, const QVariantList& leaves, int at, bool take) {
    if (!other || other == this)
        return move(leaves, at);
    const auto what = other->take(leaves);
    if (what.isEmpty())
        return;
    if (!pictures() && other->pictures()) {
        QVariantList urls;
        for (const auto& l : what) if (!l.source->path.isEmpty()) urls << QUrl::fromLocalFile(l.source->path);
        return insertFiles(at, urls);
    }
    if (pictures() != other->pictures())
        return emit said("PDF pages cannot be added to images.", "Export the page as an image first.");
    // The words that were typed into the fields of the other one come along.
    QHash<Source*, QHash<QString, QVariant>> fields;
    for (const auto& l : what) if (l.source && other->m_now.fields.contains(l.source.get())) fields[l.source.get()] = other->m_now.fields[l.source.get()];
    QList<Leaf> more = what;
    for (auto& l : more) { l.id = ++m_ids; for (auto& m : l.marks) m.id = nextMark(); touch(l); }
    at = std::clamp(at, 0, count());
    change(what.size() == 1 ? "Insert Page" : "Insert Pages", [&](State& s) {
        for (qsizetype i = 0; i < more.size(); ++i) s.leaves.insert(at + i, more[i]);
        for (auto it = fields.begin(); it != fields.end(); ++it) s.fields[it.key()] = it.value();
    });
    setCurrent(at);
    if (take && other->count() > what.size())
        other->remove(leaves);
}
void Folio::crop(const QVariantList& leaves, const QRectF& area) {
    const auto all = rows(leaves);
    if (all.isEmpty() || pictures())
        return;
    change(area.isEmpty() ? "Remove Crop" : "Crop", [&](State& s) {
        for (const int i : all) {
            auto&      l = s.leaves[i];
            const auto r = area.isEmpty() ? QRectF() : l.shown().inverted().mapRect(area) & (l.crop.isEmpty() ? QRectF(QPointF(), l.size) : l.crop);
            l.crop       = r.width() < 5 || r.height() < 5 || r == QRectF(QPointF(), l.size) ? QRectF() : r;
            touch(l);
        }
    });
}

// ---- pictures ------------------------------------------------------------------------------------------------------------------------------------------
void Folio::apply(const QVariantList& leaves, const QString& what, const QVariantMap& how, const QString& merge) {
    const auto all = rows(leaves);
    if (all.isEmpty() || !pictures())
        return;
    const Step step{what, how};
    Recipe     name;
    name.steps << step;
    const auto work = [=, this](const QHash<quint64, QSizeF>& cut) { // by the pictures themselves: while one is cut others may have gone, and places with them
        change(name.title(), [&](State& s) {
            for (const int i : rows(leaves)) {
                auto&      l  = s.leaves[i];
                Step       t  = step;
                if (what == "scale" && how.contains("part")) { // for many: a part of each one's own size
                    const auto to = l.size * how["part"].toDouble();
                    t.how = {{"width", std::max(1, int(std::lround(to.width())))}, {"height", std::max(1, int(std::lround(to.height())))}, {"dpi", how["dpi"]}};
                } else if (what == "scale" && how.contains("longest")) {
                    const auto to = l.size.scaled(QSizeF(how["longest"].toDouble(), how["longest"].toDouble()), Qt::KeepAspectRatio);
                    t.how = {{"width", std::max(1, int(std::lround(to.width())))}, {"height", std::max(1, int(std::lround(to.height())))}, {"dpi", how["dpi"]}};
                } else if (what == "take" && !how.contains("width")) {
                    const auto c = how["corners"].toList();
                    QPolygonF  p;
                    for (qsizetype k = 0; k + 1 < c.size(); k += 2) p << QPointF(c[k].toDouble() * l.size.width(), c[k + 1].toDouble() * l.size.height());
                    if (p.size() != 4) continue;
                    const auto near = [](double a, double b) { return std::abs(a - b) < 0.01; };
                    if (near(p[0].y(), p[1].y()) && near(p[1].x(), p[2].x()) && near(p[2].y(), p[3].y()) && near(p[3].x(), p[0].x()) && p[1].x() > p[0].x() && p[3].y() > p[0].y()) {
                        // An upright crop takes whole pixels: nothing is computed anew. In a large JPEG it moves by less than a block, so that it can be saved without loss.
                        const QRect all(QPoint(), l.size.toSize());
                        QRect       r(p[0].toPoint(), QSize(std::max(1, int(std::lround(p[1].x() - p[0].x()))), std::max(1, int(std::lround(p[3].y() - p[0].y())))));
                        r = r & all;
                        if (l.source && l.source->info.format == "jpeg" && std::min(l.size.width(), l.size.height()) >= 800) r = Lossless::nearest(l.source->head(), l.recipe, r) & all;
                        if (r.isEmpty()) continue;
                        p = QPolygonF{r.topLeft(), QPointF(r.x() + r.width(), r.y()), QPointF(r.x() + r.width(), r.y() + r.height()), QPointF(r.x(), r.y() + r.height())};
                        QVariantList c;
                        for (const auto& q : p) c << q.x() / l.size.width() << q.y() / l.size.height();
                        t.how["corners"] = c;
                    }
                    const auto to = Develop::sizeOf(p);
                    t.how["width"]  = to.width();
                    t.how["height"] = to.height();
                }
                const auto was = l.size;
                const auto way = Recipe::way(was, t);
                l.recipe.add(t);
                l.size = cut.contains(l.id) ? cut[l.id] : Recipe::size(was, t);
                if (!way.isIdentity())
                    for (auto& m : l.marks) m = m.mapped(way);
                if (cut.contains(l.id))
                    l.marks.clear();
                touch(l);
            }
        }, merge);
    };
    if (what != "cut")
        return work({});
    // How large it is afterwards only its pixels know.
    const auto leaves_ = take(leaves);
    m_work.start("Cropping", [=](Work::Watch& w) {
        QVariantHash sizes;
        for (qsizetype k = 0; k < leaves_.size(); ++k) {
            auto l = leaves_[k];
            l.recipe.add(step);
            const auto i = Press::the().after(l, l.recipe.steps.size(), 0, false, w.stop()); // as large as it comes out: picture() would fill the size from before with it
            if (i.isNull()) throw Trouble("Nothing is selected.");
            sizes[QString::number(l.id)] = QSizeF(i.size());
        }
        return QVariant(sizes);
    }, [=, this](const QVariant& v) {
        QHash<quint64, QSizeF> cut;
        const auto h = v.toHash();
        for (auto it = h.begin(); it != h.end(); ++it) cut[it.key().toULongLong()] = it.value().toSizeF();
        if (!rows(leaves).isEmpty()) work(cut);
    }, [this](const QString& t) { if (!t.isEmpty()) emit said("The selection could not be cropped.", t); });
}
void Folio::forget(const QVariantList& leaves, int what) {
    const auto all = rows(leaves);
    if (!all.isEmpty())
        change(what == 2 ? "Remove Camera Info" : what == 1 ? "Remove Location Info" : "Keep Metadata", [&](State& s) { for (const int i : all) { s.leaves[i].forget = what; touch(s.leaves[i]); } });
}
void Folio::weigh(double id, const QVariantMap& light) {
    if (m_weighing) {                                          // the newest wish counts
        m_weighNext = [this, id, light] { weigh(id, light); };
        return;
    }
    const auto* found = leaf(quint64(id));
    if (!found)
        return;
    auto       l     = *found;
    const auto light_ = light.isEmpty() && !l.recipe.empty() && l.recipe.steps.last().what == "light" ? l.recipe.steps.last().how : light;
    if (!l.recipe.empty() && l.recipe.steps.last().what == "light") l.recipe.steps.removeLast();
    m_weighing = true;
    Press::the().pool().start([self = QPointer(this), l, id, light_] {
        QVariantMap hill, levels;
        try {
            const auto i = Press::the().bare(l, std::min(1., 500 / std::max(l.size.width(), l.size.height())), {});
            const auto h = Develop::count(light_.isEmpty() ? i : Develop::lit(i, Develop::Light::read(light_)));
            const auto put = [&](const char* name, const std::array<int, 256>& a) { QVariantList v; for (const int n : a) v << n; hill[QLatin1String(name)] = v; };
            put("red", h.red);
            put("green", h.green);
            put("blue", h.blue);
            put("light", h.light);
            levels = Develop::levels(Develop::count(i)).map();
        } catch (const Trouble&) {}
        QMetaObject::invokeMethod(qApp, [self, id, hill, levels] {
            if (!self) return;
            self->m_weighing = false;
            emit self->weighed(id, hill, levels);
            if (const auto next = std::exchange(self->m_weighNext, {})) next();
        });
    }, 2);
}
void Folio::warm(int index, double scale) const {
    if (index < 0 || index >= count() || !m_now.leaves[index].picture())
        return;
    const auto l = m_now.leaves[index];
    Press::the().pool().start([l, scale] { try { Press::the().ready(l, scale); } catch (const Trouble&) {} }, -2);
}
QVariantMap Folio::levels(double id) const {
    const auto* found = leaf(quint64(id));
    if (!found)
        return {};
    auto l = *found;
    if (!l.recipe.empty() && l.recipe.steps.last().what == "light") l.recipe.steps.removeLast();
    try { return Develop::levels(Develop::count(Press::the().bare(l, std::min(1., 500 / std::max(l.size.width(), l.size.height())), {}))).map(); } catch (const Trouble&) { return {}; }
}
QVariantMap Folio::colourAt(double id, double x, double y) const { // as it is seen, marks and all
    auto o = order(quint64(id));
    if (!o.leaf.id)
        return {};
    o.scale = !o.leaf.picture() ? 4 : o.leaf.size.width() * o.leaf.size.height() < 4e6 ? 1 : Press::the().finest(o.leaf); // from what is in memory: nothing is read for it
    if (o.scale <= 0)
        return {};
    const double d = 0.5 / o.scale;
    o.area  = QRectF(std::floor(x / (2 * d)) * 2 * d, std::floor(y / (2 * d)) * 2 * d, 2 * d, 2 * d);
    try {
        const auto i = Press::the().sheet(o);
        if (i.isNull())
            return {};
        const QColor c(i.pixelColor(0, 0));
        return {{"colour", c}, {"alpha", c.alphaF()}};
    } catch (const Trouble&) { return {}; }
}

// ---- words, links, fields ---------------------------------------------------------------------------------------------------------------------------------
WordsPtr Folio::wordsOf(const Leaf& l) {
    if (l.source && l.source->pdf)
        if (const auto w = l.source->pdf->words(l.page); w && !w->empty())
            return w;
    return l.read;
}
WordsPtr Folio::words(quint64 id) const {
    const auto* l = leaf(id);
    if (!l)
        return {};
    if (const auto w = wordsOf(*l); w && !w->empty())
        return w;
    return m_read.value(id);
}
bool Folio::canRead(double id) const {
    const auto* l = leaf(quint64(id));
    if (!l || !l->source || !Reader::ready() || (l->picture() && l->source->info.vector))
        return false;
    const auto w = words(quint64(id));
    return !w || w->empty();
}
void Folio::read(const QVariantList& leaves, bool keep) {
    QList<Leaf> all;
    for (const auto& l : take(leaves))
        if (!l.read && l.source && (!l.source->pdf || l.source->pdf->words(l.page)->empty())) all << l;
    if (all.isEmpty())
        return;
    if (!Reader::ready())
        return emit said("Text recognition is not available.", "The language data for Tesseract is not installed.");
    m_reader.start(all.size() == 1 ? "Recognizing Text" : QStringLiteral("Recognizing Text on %1 Pages").arg(all.size()), [all](Work::Watch& w) {
        QVariantHash out;
        for (qsizetype i = 0; i < all.size(); ++i) {
            const auto&  l     = all[i];
            const double scale = l.picture() ? std::min(1., 5000 / std::max(l.size.width(), l.size.height())) : 300 / 72.;
            const auto   image = Press::the().bare(l, scale, {}, w.stop());
            // Read it the way it is seen, for it may lie on its side in the file.
            const auto   up    = Develop::turned(image, l.turn);
            auto         words = Reader::read(up, scale, w.stop(), [&](double d) { w.done = (double(i) + d) / double(all.size()); });
            w.check();
            if (l.turn % 4) {
                Leaf whole = l;
                whole.crop = {};
                words = words.moved(whole.shown().inverted());
            }
            out[QString::number(l.id)] = QVariant::fromValue(WordsPtr(std::make_shared<const Words>(words)));
        }
        return QVariant(out);
    }, [this, keep](const QVariant& v) {
        const auto h = v.toHash();
        for (auto it = h.begin(); it != h.end(); ++it) {
            const auto w = it.value().value<WordsPtr>();
            m_read[it.key().toULongLong()] = w;
            emit wordsRead(it.key().toDouble());
        }
        if (keep) {
            int found = 0;
            for (auto it = h.begin(); it != h.end(); ++it) found += !it.value().value<WordsPtr>()->empty();
            if (found)
                change("Make Text Searchable", [&](State& s) { for (auto& l : s.leaves) if (const auto w = m_read.value(l.id); w && !w->empty() && h.contains(QString::number(l.id))) { l.read = w; touch(l); } });
            emit said(found ? "You can now search and copy the text." : "No text was found.", found ? "It becomes part of the file when you save." : "");
        }
        m_finder.again();
        ++m_version;
        emit changed();
    }, [this](const QString& t) { if (!t.isEmpty()) emit said("The text could not be recognized.", t); });
}

QVariantList Folio::links(double id) const {
    QVariantList all;
    const auto*  l = leaf(quint64(id));
    if (!l || !l->source || !l->source->pdf)
        return all;
    const auto way = l->shown();
    for (const auto& k : l->source->pdf->links(l->page)) {
        auto m    = rect(way.mapRect(k.area));
        m["url"]  = k.url;
        m["page"] = k.page;
        m["to"]   = k.y;
        all << m;
    }
    return all;
}
QVariantList Folio::fields(double id) const {
    QVariantList all;
    const auto*  l = leaf(quint64(id));
    if (!l || !l->source || !l->source->pdf || !l->source->pdf->hasFields())
        return all;
    static const char* const kinds[] = {"text", "tick", "radio", "choice", "button", "signature"};
    const auto way = l->shown();
    for (const auto& f : l->source->pdf->fields(l->page)) {
        auto m        = rect(way.mapRect(f.box));
        m["id"]       = f.id;
        m["kind"]     = QLatin1String(kinds[f.kind]);
        m["label"]    = f.label.isEmpty() ? f.name : f.label;
        m["value"]    = f.value;
        m["choices"]  = f.choices;
        m["fixed"]    = f.fixed;
        m["lines"]    = f.lines;
        m["secret"]   = f.secret;
        m["editable"] = f.editable;
        m["several"]  = f.several;
        m["most"]     = f.most;
        m["size"]     = f.size;
        m["align"]    = f.align;
        all << m;
    }
    return all;
}
void Folio::setField(double id, int field, const QVariant& given) {
    const int i = at(quint64(id));
    if (i < 0 || !m_now.leaves[i].source || !m_now.leaves[i].source->pdf)
        return;
    const auto source = m_now.leaves[i].source;
    auto       value  = given;
    if (given.canConvert<QJSValue>()) value = given.value<QJSValue>().toVariant();
    if (value.typeId() == QMetaType::QVariantList || value.typeId() == QMetaType::QString || value.typeId() == QMetaType::Bool)
        if (source->pdf->set(m_now.leaves[i].page, field, value)) {
            const auto values = source->pdf->values();
            change("Fill In", [&](State& s) {
                values.isEmpty() ? void(s.fields.remove(source.get())) : void(s.fields[source.get()] = values);
                for (auto& l : s.leaves) if (l.source == source && l.page == s.leaves[i].page) touch(l);
            }, "field" + QString::number(field));
        }
}
void Folio::redact(const QString& what, const QVariantMap& rules) {
    int found = 0;
    QHash<int, QList<QRectF>> places;
    for (int i = 0; i < count(); ++i)
        if (const auto w = words(m_now.leaves[i].id))
            for (const auto& h : w->find(what, {rules["case"].toBool(), rules["accents"].toBool(), rules["words"].toBool()})) {
                places[i] += w->marks(h.from, h.from + h.count);
                ++found;
            }
    if (!found)
        return emit said(u"“%1” was not found."_s.arg(what), {});
    change("Redact", [&](State& s) {
        for (auto it = places.begin(); it != places.end(); ++it) {
            for (const auto& r : it.value()) {
                Mark m;
                m.id   = nextMark();
                m.kind = Mark::Redact;
                m.box  = r.adjusted(-1, -0.5, 1, 0.5);
                m.when = QDateTime::currentDateTime();
                s.leaves[it.key()].marks << m;
            }
            touch(s.leaves[it.key()]);
        }
    });
    emit said(counted(found, "1 match is marked.", "matches are marked."), "Marked content is permanently removed when you save.");
}
QString Folio::textOf(const QVariantList& leaves) const {
    QStringList all;
    for (const int i : rows(leaves))
        if (const auto w = words(m_now.leaves[i].id)) all << w->between(0, w->size());
    return all.join("\n\n");
}
QVariantList Folio::marksOf(double id) const {
    QVariantList all;
    if (const auto* l = leaf(quint64(id)))
        for (const auto& m : l->marks) all << QVariantMap{{"id", double(m.id)}, {"kind", Mark::name(m.kind)}, {"text", m.text}};
    return all;
}
bool Folio::hasSeals() const { return std::any_of(m_now.leaves.begin(), m_now.leaves.end(), [](const Leaf& l) { return l.has(Mark::Redact); }); }
