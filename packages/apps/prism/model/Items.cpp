#include "Items.hpp"
#include "core/Develop.hpp"
#include "core/Smooth.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QPainter>
#include <QQuickWindow>
#include <QUrl>
#include <algorithm>
#include <cmath>

Slow::Slow(QQuickItem* parent) : QQuickPaintedItem(parent) { setAntialiasing(true); }
Slow::~Slow() {
    if (m_job) *m_job = true;
}
double Slow::dots() const { return window() ? window()->effectiveDevicePixelRatio() : 1; }
void Slow::want(std::function<QImage(const Stop&)> make) {
    if (m_job) {
        m_next = std::move(make);
        *m_job = true;
        return;
    }
    run(std::move(make));
}
void Slow::run(std::function<QImage(const Stop&)> make) {
    m_job = std::make_shared<std::atomic<bool>>(false);
    const QPointer<Slow> self(this);
    Press::the().pool().start([self, job = m_job, make = std::move(make)] {
        QImage image;
        try { image = make([&] { return job->load(); }); } catch (const Trouble&) {}
        QMetaObject::invokeMethod(qApp, [self, job, image] {
            if (!self || self->m_job != job)
                return;
            self->m_job.reset();
            if (!*job) self->got(image);
            if (auto next = std::exchange(self->m_next, nullptr)) self->run(std::move(next));
        });
    }, 2);
}

// ---- the loupe -----------------------------------------------------------------------------------------------------------------------
void LoupeItem::again() {
    emit changed();
    update();
    if (!m_folio || width() < 4 || !m_folio->leaf(quint64(m_leaf)))
        return;
    if (std::abs(m_lens.power() - m_power) > 1e-6) m_lens = Lens(m_power);
    const double r    = reach();
    const QRectF need(m_at - QPointF(r, r), QSizeF(2 * r, 2 * r));
    if ((!m_patch.isNull() && m_patchArea.contains(need)) || m_asked.contains(need))
        return;
    auto o  = m_folio->order(quint64(m_leaf));
    m_asked = QRectF(m_at - QPointF(r, r) * 1.8, QSizeF(2 * r, 2 * r) * 1.8);
    o.scale = std::min(m_zoom * dots() * m_power, o.leaf.picture() ? 4. : 40.); // sharp in its middle
    const double most = 3000 / m_asked.width();
    o.scale      = std::min(o.scale, most);
    const auto area = m_asked;
    const QRectF page(QPointF(), o.leaf.seen());
    want([o, area, page](const Stop& stop) mutable {
        // Past the edge of the page lies the table.
        QImage all(Press::pixels(QRectF(QPointF(), area.size()), o.scale).size(), QImage::Format_ARGB32_Premultiplied);
        all.fill(Qt::transparent);
        o.area = area & page;
        if (o.area.isEmpty()) return all;
        const auto i = Press::the().sheet(o, stop);
        QPainter(&all).drawImage(QPointF((o.area.x() - area.x()) * o.scale, (o.area.y() - area.y()) * o.scale), i);
        all.setText("scale", QString::number(o.scale, 'g', 17));
        all.setText("x", QString::number(area.x(), 'g', 17));
        all.setText("y", QString::number(area.y(), 'g', 17));
        return all;
    });
}
void LoupeItem::got(const QImage& image) {
    m_patch      = image;
    m_patchScale = image.text("scale").toDouble();
    if (m_patchScale <= 0) m_patch = {};
    m_patchArea = QRectF(QPointF(image.text("x").toDouble(), image.text("y").toDouble()), QSizeF(image.size()) / std::max(1e-9, m_patchScale));
    m_asked     = {};
    update();
}
void LoupeItem::paint(QPainter* p) {
    if (m_patch.isNull())
        return;
    const double r    = reach() * m_patchScale;
    const auto   c    = (m_at - m_patchArea.topLeft()) * m_patchScale;
    const int    side = std::max(2, int(std::ceil(2 * r)));
    QImage       around(side, side, QImage::Format_ARGB32_Premultiplied);
    around.fill(Qt::transparent);
    QPainter(&around).drawImage(QPointF(side / 2. - c.x(), side / 2. - c.y()), m_patch);
    const auto seen = m_lens.look(around, m_lens.reach(), int(std::lround(width() * dots())));
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->drawImage(QRectF(0, 0, width(), height()), seen);
}

// ---- what is chosen of a picture ----------------------------------------------------------------------------------------------------------
void AreaItem::setArea(const QVariantMap& a) {
    if (m_area == a)
        return;
    m_area = a;
    emit changed();
    if (!a.contains("seed")) {
        m_image = {};
        return update();
    }
    const auto* l = m_folio ? m_folio->leaf(quint64(a["leaf"].toDouble())) : nullptr;
    if (!l)
        return update();
    want([l = *l, a, tint = m_tint](const Stop& stop) {
        const auto whole = Press::the().picture(l, stop);
        if (whole.isNull() || stop()) return QImage();
        const auto mask = Recipe::mask(whole, a);
        const auto k    = std::min(1., 1600. / std::max(mask.width(), mask.height()));
        const auto m    = k < 1 ? mask.scaled((QSizeF(mask.size()) * k).toSize().expandedTo({1, 1}), Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Alpha8) : mask.convertToFormat(QImage::Format_Alpha8);
        QImage out(m.size(), QImage::Format_ARGB32_Premultiplied);
        const auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < m.width() && y < m.height() && m.constScanLine(y)[x] > 127; };
        const QRgb fill = qPremultiply(qRgba(tint.red(), tint.green(), tint.blue(), 90)), edge = qPremultiply(qRgba(tint.red(), tint.green(), tint.blue(), 255));
        for (int y = 0; y < m.height(); ++y) {
            auto* d = reinterpret_cast<QRgb*>(out.scanLine(y));
            for (int x = 0; x < m.width(); ++x) d[x] = !in(x, y) ? 0 : in(x - 1, y) && in(x + 1, y) && in(x, y - 1) && in(x, y + 1) ? fill : edge;
        }
        return out;
    });
}
void AreaItem::paint(QPainter* p) {
    if (m_area.isEmpty())
        return;
    if (!m_image.isNull() && m_area.contains("seed"))
        return p->drawImage(QRectF(0, 0, width(), height()), m_image, QRectF(m_image.rect()));
    if (!m_area.contains("points"))
        return;
    const auto shape = Recipe::shape(m_area, QSizeF(width(), height()));
    // Two lines, a light one and a dark dashed one, can be seen on everything, and need not march for it.
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QColor(255, 255, 255, 230), 1.5));
    p->drawPath(shape);
    QPen dash(QColor(20, 20, 22, 230), 1.5);
    dash.setDashPattern({4, 4});
    p->setPen(dash);
    p->drawPath(shape);
}

// ---- ink --------------------------------------------------------------------------------------------------------------------------------------
void InkItem::paint(QPainter* p) {
    p->setPen(Qt::NoPen);
    p->setBrush(m_colour);
    if (!m_strokes.isEmpty()) {
        for (const auto& s : m_strokes) {
            const auto n = s.toList();
            QPolygonF  line;
            for (qsizetype i = 0; i + 1 < n.size(); i += 2) line << QPointF(n[i].toDouble(), n[i + 1].toDouble());
            if (line.size() == 1) line << line[0] + QPointF(0.01, 0);
            p->drawPath(Smooth::ribbon(line, std::max(2., height() / 60)));
        }
        return;
    }
    const auto image = m_ink["image"].value<QImage>();
    Mark       m;
    m.kind  = Mark::Sign;
    m.line  = m_colour;
    m.width = m_ink["wide"].toDouble();
    m.image = image;
    for (const auto& q : m_ink["points"].toList()) m.points << q.toPointF();
    const double ratio = std::max(0.1, m_ink.value("ratio", 3.).toDouble());
    QSizeF       s(ratio, 1);
    s.scale(size(), Qt::KeepAspectRatio);
    m.box = QRectF(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2), s);
    Draw::one(*p, m, {boundingRect()});
}

// ---- two pictures ----------------------------------------------------------------------------------------------------------------------------
DiffItem::DiffItem(QQuickItem* parent) : Slow(parent) { connect(this, &DiffItem::changed, this, &DiffItem::again); }
void DiffItem::again() {
    const auto* a = m_folio ? m_folio->leaf(quint64(m_leaf)) : nullptr;
    const auto* b = m_other ? m_other->leaf(quint64(m_with)) : m_folio ? m_folio->leaf(quint64(m_with)) : nullptr;
    if (!a || !b)
        return;
    auto oa = m_folio->order(a->id), ob = (m_other ? m_other.data() : m_folio.data())->order(b->id);
    want([oa, ob](const Stop& stop) mutable {
        oa.scale     = std::min(oa.leaf.picture() ? 1. : 3., 2000 / std::max(oa.leaf.seen().width(), oa.leaf.seen().height()));
        const auto x = Press::the().sheet(oa, stop);
        ob.scale     = double(x.width()) / ob.leaf.seen().width();
        const auto y = Press::the().sheet(ob, stop);
        return x.isNull() || y.isNull() ? QImage() : Develop::difference(x, y);
    });
}
void DiffItem::paint(QPainter* p) {
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    if (!m_image.isNull()) p->drawImage(boundingRect(), m_image, QRectF(m_image.rect()));
}

// ---- light -----------------------------------------------------------------------------------------------------------------------------------------
void HillItem::paint(QPainter* p) {
    const auto hill = [&](const char* name) {
        const auto  counts = m_counts[QLatin1String(name)].toList();
        QPainterPath path(QPointF(0, height()));
        if (counts.size() != 256) return path;
        // The square root keeps low hills in sight next to a high one; the highest thousandth is cut, or one plain sky would be all there is.
        QList<double> v;
        for (const auto& c : counts) v << std::sqrt(c.toDouble());
        auto sorted = v;
        std::sort(sorted.begin(), sorted.end());
        const double top = std::max(1., sorted[251]);
        for (int i = 0; i < 256; ++i) path.lineTo(width() * i / 255., height() * (1 - std::min(1., v[i] / top)));
        path.lineTo(width(), height());
        path.closeSubpath();
        return path;
    };
    p->setPen(Qt::NoPen);
    p->setCompositionMode(m_dark ? QPainter::CompositionMode_Plus : QPainter::CompositionMode_SourceOver);
    const int a = m_dark ? 150 : 95;
    p->setBrush(QColor(224, 62, 54, a));
    p->drawPath(hill("red"));
    p->setBrush(QColor(52, 168, 83, a));
    p->drawPath(hill("green"));
    p->setBrush(QColor(48, 120, 220, a));
    p->drawPath(hill("blue"));
    p->setCompositionMode(QPainter::CompositionMode_SourceOver);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(m_dark ? QColor(235, 235, 240, 200) : QColor(40, 40, 44, 190), 1.2));
    p->drawPath(hill("light"));
}

// ---- small pictures of files ----------------------------------------------------------------------------------------------------------------------
namespace {
    class SmallAnswer : public QQuickImageResponse, public QRunnable {
      public:
        SmallAnswer(QString path, QSize size) : m_path(std::move(path)), m_size(size.isEmpty() ? QSize(256, 256) : size) { setAutoDelete(false); }
        QQuickTextureFactory* textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
        void cancel() override { m_stop = true; }
        void run() override {
            try {
                if (!m_stop && QFile::exists(m_path)) {
                    if (Picture::isPicture(m_path)) m_image = Picture::read(Safe::read(m_path, 200 << 20), m_path, nullptr, 0, m_size);
                    else if (const auto pdf = Pdf::open(Safe::read(m_path, 200 << 20), {}, nullptr); pdf && pdf->pages() > 0) {
                        const auto s = pdf->size(0);
                        m_image = pdf->render(0, std::min(m_size.width() / s.width(), m_size.height() / s.height()), QRectF(QPointF(), s), {}, [this] { return m_stop.load(); });
                    }
                }
            } catch (const Trouble&) {}
            if (!m_image.isNull() && (m_image.width() > m_size.width() || m_image.height() > m_size.height())) m_image = m_image.scaled(m_size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            emit finished();
        }

      private:
        QString           m_path;
        QSize             m_size;
        QImage            m_image;
        std::atomic<bool> m_stop = false;
    };
}
QQuickImageResponse* Small::requestImageResponse(const QString& id, const QSize& size) {
    auto* a = new SmallAnswer(QUrl::fromPercentEncoding(id.toUtf8()), size);
    QThreadPool::globalInstance()->start(a);
    return a;
}
