#include "SheetItem.hpp"
#include "Glass.hpp"

#include <QCoreApplication>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QTimerEvent>
#include <algorithm>
#include <cmath>

namespace {
    constexpr double SIDE = 4096, AREA = 6e6, FIRST = 1.5e6;   // the most pixels that a whole page gets: 24 MB; and what is made of it at first
    struct Layer {                                             // one picture with its textures, drawn plainly or through the sliders
        QSGTexture *picture = nullptr, *edges = nullptr;
        QSGImageNode* plain = nullptr;
        GlassNode*    glass = nullptr;
        void drop(QSGNode* parent) {
            for (QSGNode* n : {static_cast<QSGNode*>(plain), static_cast<QSGNode*>(glass)}) if (n) { parent->removeChildNode(n); delete n; }
            delete picture;
            delete edges;
            *this = {};
        }
    };
    struct Node : QSGTransformNode {                           // one of these, for the software renderer keeps the place only of such
        Layer base, part;
        ~Node() override { base.drop(this); part.drop(this); }
    };
    bool cards(QQuickWindow* w) { return w && w->rendererInterface() && QSGRendererInterface::isApiRhiBased(w->rendererInterface()->graphicsApi()); }
}

SheetItem::SheetItem(QQuickItem* parent) : QQuickItem(parent) { setFlag(ItemHasContents); }
SheetItem::~SheetItem() { halt(); }
void SheetItem::halt() {                                       // what is being made is not wanted any more
    if (!m_job)
        return;
    m_job->stopped = true;
    (m_job->whole ? m_base : m_part).stale = true;
    m_job.reset();
}
void SheetItem::changed() {
    if (m_folio && m_base.raw && !m_base.stale)
        if (const auto o = m_folio->order(m_leaf); byCard(o)) {
            m_light = Develop::Light::read(o.live->how);
            update();
            if (m_light.sharpness <= 0 || !m_base.edges.isNull())
                return;
        }
    m_base.stale = m_part.stale = true;
    soon(0);
}
void SheetItem::setFolio(Folio* f) {
    if (m_folio == f)
        return;
    if (m_folio)
        m_folio->disconnect(this);
    m_folio = f;
    if (f)
        connect(f, &Folio::redraw, this, [this](quint64 id) { if (id == m_leaf) changed(); });
    halt();
    m_base.stale = m_part.stale = true;
    soon(0);
    emit folioChanged();
}
void SheetItem::setLeaf(double id) {
    if (m_leaf == quint64(id))
        return;
    halt();
    m_leaf = quint64(id);
    m_base = {};                                               // another page must not be shown in its place, not even for a moment
    m_part = {};
    m_base.fresh = m_part.fresh = true;
    soon(0);
    update();
    emit leafChanged();
    emit readyChanged();
}
void SheetItem::setRev(double r) {
    if (m_rev == r)
        return;
    m_rev = r;
    m_base.stale = m_part.stale = true;
    soon(0);
    emit revChanged();
}
void SheetItem::setView(const QRectF& v) {
    if (m_view == v)
        return;
    m_view = v;
    if (scale() > m_base.scale * 1.02)
        soon(away() ? 200 : 16);
    emit viewChanged();
}
void SheetItem::setSmall(bool on) {
    if (std::exchange(m_small, on) != on)
        emit smallChanged();
}
void SheetItem::geometryChange(const QRectF& now, const QRectF& was) {
    QQuickItem::geometryChange(now, was);
    if (now.size() == was.size())
        return;
    soon(away() ? 200 : m_base.image.isNull() ? 0 : 30);       // while the fingers move it is only stretched
    update();
}
void SheetItem::itemChange(ItemChange change, const ItemChangeData& data) {
    if (change == ItemVisibleHasChanged && !data.boolValue) {
        m_rest.stop();
        halt();
    } else if (change == ItemVisibleHasChanged || change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged)
        soon(0);
    QQuickItem::itemChange(change, data);
}
void SheetItem::soon(int ms) {
    if (!isVisible())
        return;
    if (ms == 0 || !m_rest.isActive() || ms >= 25 || m_late)   // a zoom that goes on puts it off; a page that is pushed does not
        m_rest.start(ms, this);
    m_late = ms >= 200;
}
void SheetItem::timerEvent(QTimerEvent* e) {
    if (e->timerId() == m_rest.timerId()) {
        m_rest.stop();
        ask();
    } else
        QQuickItem::timerEvent(e);
}
bool   SheetItem::away() const { return (m_view.width() > 0) != (m_view.height() > 0); } // a page that is ready beside the window, but not in it
double SheetItem::dots() const { return window() ? window()->effectiveDevicePixelRatio() : 1; }
double SheetItem::scale() const {
    const auto* l = m_folio ? m_folio->leaf(m_leaf) : nullptr;
    return l && width() > 0 ? width() * dots() / l->seen().width() : 0;
}
QRectF SheetItem::seen(const QSizeF& size) const {
    const double unit = size.width() / std::max(1., width());
    return (m_view.isEmpty() ? QRectF(QPointF(), size) : QRectF(m_view.x() * unit, m_view.y() * unit, m_view.width() * unit, m_view.height() * unit)) & QRectF(QPointF(), size);
}
bool SheetItem::sharp() const {
    const double want = scale();
    if (m_base.image.isNull() || m_base.stale || want <= 0) return false;
    return m_base.scale >= want * 0.98 || (!m_part.image.isNull() && !m_part.stale && std::abs(m_part.scale - want) < want * 0.01 && m_part.area.contains(seen(m_size)));
}
QVariantMap SheetItem::colourAt(double x, double y) const {
    const double unit = m_size.width() / std::max(1., width());
    const auto   from = [&](const Shown& s) -> QVariantMap {
        if (s.image.isNull()) return {};
        const auto   first = Press::pixels(s.area.isEmpty() ? QRectF(QPointF(), m_size) : s.area, s.scale).topLeft();
        const QPoint p(int(std::floor(x * unit * s.scale)) - first.x(), int(std::floor(y * unit * s.scale)) - first.y());
        if (!s.image.rect().contains(p)) return {};
        const auto c = s.image.pixelColor(p);
        return {{"colour", QColor(c.rgb())}, {"alpha", c.alphaF()}};
    };
    const auto fine = from(m_part);
    return fine.isEmpty() ? from(m_base) : fine;
}
bool SheetItem::byCard(const Press::Order& o) const {          // marks are not lit with the picture, so where there are any the processor does it
    return o.live && o.live->what == "light" && o.leaf.picture() && o.leaf.marks.isEmpty() && o.prints.isEmpty() && cards(window());
}

void SheetItem::ask() {
    if (!m_folio || !m_leaf || width() < 1 || height() < 1 || !window() || !isVisible())
        return;
    auto o = m_folio->order(m_leaf);
    if (!o.leaf.id)
        return;
    const auto   size = o.leaf.seen(), see = seen(size).size();
    const bool   none = m_base.image.isNull(), out = away();
    const double want = scale(), dots = size.width() * size.height(), limit = std::min({want, SIDE / std::max(size.width(), size.height()), std::sqrt(AREA / dots)});
    const bool   large = !out && (want > limit * 1.02 || dots > 3 * std::max(1., see.width() * see.height()));
    if (out && !none && !m_base.stale) return;                 // it is made sharp when it comes nearer
    const double most = out || (none && large) ? std::min(limit, std::sqrt(FIRST / dots)) : limit; // at once, if not at its finest: that follows for the part that is seen
    // The whole of it comes first. When that is there and one looks at a small part of it, only that part is made sharp.
    const bool closer = !none && m_size == size && large && want > m_base.scale * 1.02;
    const auto view   = seen(size);
    const bool part   = closer && !view.isEmpty() && (m_part.image.isNull() || m_part.stale || std::abs(m_part.scale - want) > want * 0.01 || !m_part.area.contains(view));
    const bool whole  = none || m_base.stale || m_size != size || (!closer && !out && std::abs(most - m_base.scale) > m_base.scale * 0.01);
    if (!closer && !m_part.image.isNull() && !whole) {         // the whole is sharp enough again
        m_part       = {};
        m_part.fresh = true;
        update();
    }
    if (!part && !whole)
        return;
    auto job   = std::make_shared<Job>();
    job->whole = !part;
    job->scale = part ? want : most;
    if (m_job) {                                               // one at a time; for another size what is being made is not waited for
        if (m_job->whole == job->whole && std::abs(m_job->scale - job->scale) < job->scale * 0.01) return;
        if (m_job->whole && none) return;                      // but something is to be seen first
        halt();
    }
    o.scale = job->scale;
    if (part) {
        // At another size only what is seen, which is there sooner; when it is pushed about, some more on each side.
        const double rim = !m_part.image.isNull() && std::abs(m_part.scale - want) <= want * 0.01 ? std::max(view.width(), view.height()) * 0.2 : 0;
        o.area = view.adjusted(-rim, -rim, rim, rim) & QRectF(QPointF(), size);
        if (o.area.width() * o.area.height() * want * want > 9e6)
            o.area = view;
    }
    const bool raw   = byCard(o);
    double     sigma = 0;
    if (raw) {
        const auto light = Develop::Light::read(o.live->how);
        if (light.sharpness > 0) sigma = Develop::softness(o.leaf.size) * o.scale;
        if (!o.leaf.recipe.empty() && o.leaf.recipe.steps.last().what == "light") o.leaf.recipe.steps.removeLast();
        o.live.reset();
    }
    (part ? m_part : m_base).stale = false;
    m_job = job;
    const QPointer<SheetItem> self(this);
    const bool ahead = !m_small && !m_folio->pictures();
    Press::the().pool().start([self, job, o, size, raw, sigma, ahead] {
        QImage  image, edges;
        QString trouble;
        const auto stop = [&] { return job->stopped.load(); };
        try {
            image = Press::the().sheet(o, stop);
            if (sigma > 0 && !image.isNull()) edges = GlassNode::edges(image, sigma);
        } catch (const Trouble& t) {
            trouble = t.text;
        }
        if (job->stopped)
            return;
        QMetaObject::invokeMethod(qApp, [self, job, o, size, raw, image, edges, trouble] {
            if (!self || self->m_job != job)
                return;
            self->m_job.reset();
            self->m_trouble = trouble;
            auto& to = job->whole ? self->m_base : self->m_part;
            to.image = image;
            to.edges = edges;
            to.scale = o.scale;
            to.area  = o.area;
            to.raw   = raw;
            to.fresh = true;
            if (job->whole) {
                self->m_size = size;
                if (!self->m_part.image.isNull() && size != self->m_size) self->m_part = {};
            }
            if (raw)
                if (const auto now = self->m_folio ? self->m_folio->order(self->m_leaf) : Press::Order(); now.live) self->m_light = Develop::Light::read(now.live->how);
            self->update();
            emit self->readyChanged();
            if (!image.isNull() && !self->m_rest.isActive()) self->ask(); // else its size still changes, or there is nothing to be had: asked again at once, that would go on for ever
        });
        if (ahead && o.leaf.source && o.leaf.source->pdf && !stop()) // a hand that comes to this page finds its words, links and fields read already
            o.leaf.source->pdf->ahead(o.leaf.page);
    }, m_small ? -1 : away() ? 0 : quint64(m_folio->currentLeaf()) == m_leaf ? 3 : 1); // the page that one looks at first, then those beside it, then the small ones
}

QSGNode* SheetItem::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
    auto* node = static_cast<Node*>(old);
    if (m_base.image.isNull()) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = new Node;
        m_base.fresh = m_part.fresh = true;
    }
    const auto put = [&](Layer& l, Shown& s, const QRectF& rect, bool pixels) {
        if (std::exchange(s.fresh, false)) {
            l.drop(node);
            if (s.image.isNull()) return;
            l.picture = window()->createTextureFromImage(s.image);
            if (!s.edges.isNull()) l.edges = window()->createTextureFromImage(s.edges);
            if (s.raw) l.glass = new GlassNode;
            else l.plain = window()->createImageNode();
        }
        if (l.glass) l.glass->set(rect, l.picture, l.edges, m_light, pixels);
        else if (l.plain) {
            l.plain->setTexture(l.picture);
            l.plain->setRect(rect);
            l.plain->setFiltering(pixels ? QSGTexture::Nearest : QSGTexture::Linear);
        }
        for (QSGNode* n : {static_cast<QSGNode*>(l.glass), static_cast<QSGNode*>(l.plain)}) if (n && !n->parent()) node->appendChildNode(n); // only when it has its picture
    };
    // Much enlarged, a picture shows its pixels.
    const bool renewed = m_base.fresh;
    put(node->base, m_base, boundingRect(), m_folio && m_folio->pictures() && width() / std::max(1., m_size.width()) >= 4);
    const double k  = width() / std::max(1., m_size.width());
    const auto   px = m_part.image.isNull() ? QRect() : Press::pixels(m_part.area, m_part.scale);
    if (renewed) m_part.fresh = true;                          // it lies on top
    put(node->part, m_part, QRectF(px.x() / m_part.scale * k, px.y() / m_part.scale * k, px.width() / m_part.scale * k, px.height() / m_part.scale * k), false);
    return node;
}

// ---- moving pictures ---------------------------------------------------------------------------------------------------------------------
Reel::Reel(QQuickItem* parent) : QQuickItem(parent) { setFlag(ItemHasContents); }
void Reel::setLeaf(double id) {
    if (m_leaf == quint64(id))
        return;
    m_leaf = quint64(id);
    m_frames.clear();
    m_index = 0;
    m_timer.stop();
    update();
    emit sourceChanged();
    emit loaded();
    emit playingChanged();
    const auto* l = m_folio ? m_folio->leaf(m_leaf) : nullptr;
    if (!l || !l->source || !l->source->info.moving)
        return;
    const QPointer<Reel> self(this);
    QThreadPool::globalInstance()->start([self, source = l->source, id = m_leaf] {
        QList<Picture::Frame> all;
        try { all = Picture::frames(source->bytes()); } catch (const Trouble&) {}
        QMetaObject::invokeMethod(qApp, [self, all, id] {
            if (!self || self->m_leaf != id)
                return;
            self->m_frames = all;
            self->update();
            emit self->loaded();
            emit self->indexChanged();
        });
    });
}
void Reel::setIndex(int i) {
    if (!count())
        return;
    m_index = ((i % count()) + count()) % count();
    update();
    emit indexChanged();
}
void Reel::setPlaying(bool on) {
    if (on == m_timer.isActive() || (on && count() < 2))
        return;
    on ? m_timer.start(ms(), Qt::PreciseTimer, this) : m_timer.stop();
    emit playingChanged();
}
void Reel::timerEvent(QTimerEvent* e) {
    if (e->timerId() != m_timer.timerId())
        return QQuickItem::timerEvent(e);
    if (!window() || !window()->isExposed())                   // on another desktop: nothing moves until it is seen again
        return m_timer.start(250, Qt::CoarseTimer, this);
    setIndex(m_index + 1);
    m_timer.start(ms(), Qt::PreciseTimer, this);
}
QSGNode* Reel::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
    auto* node = static_cast<QSGImageNode*>(old);
    if (frame().isNull()) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
    }
    node->setTexture(window()->createTextureFromImage(frame()));
    node->setRect(boundingRect());
    return node;
}
