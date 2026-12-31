#include "Views.hpp"
#include "Bake.hpp"
#include "Light.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGTexture>
#include <QSGTextureMaterial>
#include <cmath>

void Scope::paint(QPainter* p) {
    const double scale = window() ? window()->effectiveDevicePixelRatio() : 1;
    const QSize  size(std::max(1, int(width() * scale)), std::max(1, int(height() * scale)));
    auto         faint = m_line;
    p->setRenderHint(QPainter::Antialiasing);
    if (m_kind == "vectors") {
        const int    side = std::min(size.width(), size.height());
        const QRectF where((width() - side / scale) / 2, (height() - side / scale) / 2, side / scale, side / scale);
        if (!m_picture.isNull())
            p->drawImage(where, Light::drawVectors(m_picture, side));
        faint.setAlphaF(0.5F);
        p->setPen(QPen(faint, 1));
        p->drawEllipse(where.adjusted(0.5, 0.5, -0.5, -0.5));
        p->drawLine(QPointF(where.center().x(), where.top()), QPointF(where.center().x(), where.bottom()));
        p->drawLine(QPointF(where.left(), where.center().y()), QPointF(where.right(), where.center().y()));
        for (const auto& pure : {QColor(191, 0, 0), QColor(191, 191, 0), QColor(0, 191, 0), QColor(0, 191, 191), QColor(0, 0, 191), QColor(191, 0, 191)}) { // where the bars of a test card at 75 % lie
            const auto at = where.topLeft() + Light::placeOf(Light::of(pure.rgb()), side) / scale;
            p->setPen(QPen(pure.lighter(130), 1));
            p->drawRect(QRectF(at.x() - 3.5, at.y() - 3.5, 7, 7));
        }
        return;
    }
    if (!m_picture.isNull())
        p->drawImage(QRectF(0, 0, width(), height()), m_kind == "histogram" ? Light::drawHistogram(m_picture, size) : Light::drawWaveform(m_picture, size, m_kind == "parade"));
    faint.setAlphaF(0.35F);
    p->setPen(QPen(faint, 1));
    if (m_kind != "histogram")
        for (const double part : {0., 0.25, 0.5, 0.75, 1.}) {  // black, the quarters, white
            const double y = std::round(1 + part * (height() - 2)) - 0.5;
            p->drawLine(QPointF(0, y), QPointF(width(), y));
        }
    else
        p->drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));
}

namespace {
    // A picture as a rectangle or as a disc: a fan of triangles around the middle.
    struct Disc : QSGGeometryNode {
        std::unique_ptr<QSGTexture> texture;
        QSGOpaqueTextureMaterial    ink;
        QSGGeometry                 fan{QSGGeometry::defaultAttributes_TexturedPoint2D(), 0};
        Disc() {
            fan.setDrawingMode(QSGGeometry::DrawTriangles);
            setGeometry(&fan);
            setMaterial(&ink);
        }
        void place(const QRectF& r, double wide, double high, bool turned, bool round) {
            const int corners = round ? 128 : 4;
            fan.allocate(3 * corners);
            auto*      v  = fan.vertexDataAsTexturedPoint2D();
            const auto at = [&](double x, double y) {          // x, y: −½ … ½ of the item
                v++->set(float(r.center().x() + x * r.width()), float(r.center().y() + y * r.height()), float(0.5 + (turned ? -x : x) * wide), float(0.5 + y * high));
            };
            const auto corner = [&](int i) {
                if (round)
                    at(std::cos(2 * M_PI * i / corners) / 2, std::sin(2 * M_PI * i / corners) / 2);
                else
                    at(i % 4 == 0 || i % 4 == 3 ? -0.5 : 0.5, i % 4 < 2 ? -0.5 : 0.5);
            };
            for (int i = 0; i < corners; ++i)
                at(0, 0), corner(i), corner(i + 1);
            markDirty(DirtyGeometry);
        }
    };
}

CameraView::CameraView(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    connect(this, &CameraView::changed, this, &QQuickItem::update);
}
void CameraView::setRecorder(Recorder* r) {
    if (m_recorder)
        m_recorder->disconnect(this);
    m_recorder = r;
    if (r) {
        connect(r, &Recorder::pictured, this, [this] { m_new = true; update(); });
        connect(r, &Recorder::stateChanged, this, [this] { m_new = true; update(); });
    }
    emit changed();
}
QSGNode* CameraView::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
    auto* node = static_cast<Disc*>(old);
    if (!m_recorder || m_recorder->picture().isNull() || width() < 1 || height() < 1) {
        delete node;
        return nullptr;
    }
    const auto& picture = m_recorder->picture();
    if (!node)
        node = new Disc, m_new = true;
    if (std::exchange(m_new, false)) {
        node->texture.reset(window()->createTextureFromImage(picture, QQuickWindow::TextureIsOpaque));
        node->texture->setFiltering(QSGTexture::Linear);
        node->ink.setTexture(node->texture.get());
        node->markDirty(QSGNode::DirtyMaterial);
    }
    // It fills the item: what is too much is cut off at both sides.
    const double scale = std::max(width() / picture.width(), height() / picture.height());
    const double wide = width() / scale / picture.width(), high = height() / scale / picture.height();
    const bool   turned = m_mirrored != m_recorder->shot().value("mirror").toBool();
    node->place(boundingRect(), wide, high, turned, m_round);
    return node;
}

void PastLevels::setRecorder(Recorder* r) {
    if (m_recorder)
        m_recorder->disconnect(this);
    m_recorder = r;
    if (r)
        connect(r, &Recorder::heard, this, [this] { update(); });
    emit changed();
}
void PastLevels::paint(QPainter* p) {
    if (!m_recorder)
        return;
    const auto&      past = m_recorder->past();
    constexpr double STEP = 3, WIDE = 2;                       // one bar for 50 ms
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    p->setBrush(m_colour);
    for (qsizetype i = past.size() - 1, n = 0; i >= 0 && n * STEP < width(); --i, ++n) {
        const double high = std::max(2., Sound::share(double(past[i]), -60) * height());
        p->drawRoundedRect(QRectF(width() - (double(n) + 1) * STEP, (height() - high) / 2, WIDE, high), 1, 1);
    }
}

void TitleView::paint(QPainter* p) {
    const double scale = window() ? window()->effectiveDevicePixelRatio() : 1;
    const auto   film  = Film::fromMap({{"titles", QVariantList{m_title}}});
    if (!film.titles.isEmpty() && width() > 2 && height() > 2)
        p->drawImage(QRectF(0, 0, width(), height()), Bake::paint(film.titles.first(), {int(width() * scale), int(height() * scale)}));
}
