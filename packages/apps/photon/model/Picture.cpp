#include "Picture.hpp"
#include "Player.hpp"

#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QRunnable>
#include <QSGImageNode>
#include <QSGRendererInterface>
#include <QSGTexture>
#include <QTimer>
#include <cmath>

namespace {
    // Draws into a texture when the window is about to be drawn, in the thread that does it.
    class Node : public QObject, public QSGNode {
      public:
        Node(QQuickWindow* w, std::shared_ptr<Engine::Canvas> c, bool gl) : canvas(std::move(c)), m_window(w), m_gl(gl) {
            image = w->createImageNode();
            image->setOwnsTexture(true);
            image->setFiltering(QSGTexture::Linear);
            image->setFlag(QSGNode::OwnedByParent);
            appendChildNode(image);
            if (gl) {
                connect(w, &QQuickWindow::beforeRendering, this, &Node::draw, Qt::DirectConnection);
                connect(w, &QQuickWindow::frameSwapped, this, [this] { if (m_drew) canvas->shown(); m_drew = false; }, Qt::DirectConnection);
            }
        }
        void sync(const QSize& size, const QRectF& where) {
            pending = true;
            if (m_gl && (!m_target || m_target->size() != size)) {
                m_target = std::make_unique<QOpenGLFramebufferObject>(size, QOpenGLFramebufferObject::NoAttachment, GL_TEXTURE_2D, GL_RGBA8);
                image->setTexture(QNativeInterface::QSGOpenGLTexture::fromNative(m_target->texture(), m_window, size));
            } else if (!m_gl) {
                const auto picture = canvas->paint(size);
                image->setTexture(m_window->createTextureFromImage(picture, QQuickWindow::TextureIsOpaque));
                if (probe)
                    probe(picture.scaled(Picture::SMALL, Qt::KeepAspectRatio, Qt::FastTransformation));
            }
            image->setRect(where);
            image->setSourceRect(QRectF(QPointF(), QSizeF(size)));
            image->markDirty(QSGNode::DirtyMaterial);
        }
        std::shared_ptr<Engine::Canvas>     canvas;
        QSGImageNode*                       image = nullptr;
        std::function<void(const QImage&)>  probe;             // set for one picture
        bool                                pending = false;

      private:
        void draw() {
            if (!std::exchange(pending, false) || !m_target)
                return;
            // The window leaves blending on, and mpv does not turn it off: the colours of its passes would add up.
            m_window->beginExternalCommands();
            QQuickOpenGLUtils::resetOpenGLState();
            canvas->paint(m_target->handle(), m_target->size());
            m_drew = true;
            if (const auto tell = std::exchange(probe, nullptr)) {
                const auto small = m_target->size().scaled(Picture::SMALL, Qt::KeepAspectRatio).expandedTo({1, 1});
                if (!m_small || m_small->size() != small)
                    m_small = std::make_unique<QOpenGLFramebufferObject>(small, QOpenGLFramebufferObject::NoAttachment, GL_TEXTURE_2D, GL_RGBA8);
                auto* gl = QOpenGLContext::currentContext()->extraFunctions();
                gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, m_target->handle());
                gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_small->handle());
                gl->glDisable(GL_SCISSOR_TEST);
                gl->glBlitFramebuffer(0, 0, m_target->width(), m_target->height(), 0, 0, small.width(), small.height(), GL_COLOR_BUFFER_BIT, GL_LINEAR);
                gl->glBindFramebuffer(GL_FRAMEBUFFER, m_small->handle());
                QImage out(small, QImage::Format_RGBA8888);
                gl->glPixelStorei(GL_PACK_ALIGNMENT, 4);
                gl->glReadPixels(0, 0, small.width(), small.height(), GL_RGBA, GL_UNSIGNED_BYTE, out.bits());
                tell(out.convertToFormat(QImage::Format_RGB32));
            }
            QQuickOpenGLUtils::resetOpenGLState();
            m_window->endExternalCommands();
        }
        QQuickWindow*                             m_window;
        std::unique_ptr<QOpenGLFramebufferObject> m_target, m_small;
        bool                                      m_gl, m_drew = false;
    };
    // The canvas must end where it lives.
    class Farewell : public QRunnable {
      public:
        explicit Farewell(std::shared_ptr<Engine::Canvas> c) : m_canvas(std::move(c)) {}
        void run() override { m_canvas.reset(); }

      private:
        std::shared_ptr<Engine::Canvas> m_canvas;
    };
}

Picture::Picture(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    connect(this, &Picture::probingChanged, this, &QQuickItem::update);
}
Picture::~Picture() { releaseResources(); }

void Picture::setPlayer(Player* p) {
    if (m_player == p)
        return;
    releaseResources();
    disconnect(m_redraw);
    m_player = p, m_told = false;
    if (p)
        m_redraw = connect(p->engine(), &Engine::redraw, this, &QQuickItem::update);
    update();
    emit playerChanged();
}

void Picture::releaseResources() {
    if (m_canvas && window())
        window()->scheduleRenderJob(new Farewell(std::move(m_canvas)), QQuickWindow::BeforeSynchronizingStage);
    m_canvas.reset();
}
void Picture::geometryChange(const QRectF& now, const QRectF& before) {
    QQuickItem::geometryChange(now, before);
    if (now.size() != before.size())
        update();
}
void Picture::itemChange(ItemChange change, const ItemChangeData& data) {
    if (change == ItemDevicePixelRatioHasChanged || change == ItemVisibleHasChanged)
        update();
    // A window that goes takes its OpenGL along. The canvas has to end before that, while it can still clear up.
    if (change == ItemSceneChange) {
        disconnect(m_ends);
        if (data.window)
            m_ends = connect(data.window, &QQuickWindow::sceneGraphInvalidated, this, [this] { m_canvas.reset(); }, Qt::DirectConnection);
    }
    QQuickItem::itemChange(change, data);
}

QSGNode* Picture::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
    auto* node = static_cast<Node*>(old);
    if (!m_player || width() < 1 || height() < 1) {
        delete node;
        return nullptr;
    }
    const bool gl = window()->rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL;
    if (!m_canvas) {
        delete node, node = nullptr;
        if (gl)
            QQuickOpenGLUtils::resetOpenGLState();
        m_canvas = m_player->engine()->canvas(gl);
        if (!std::exchange(m_told, true))                      // films wait for this
            QMetaObject::invokeMethod(m_player, "ready", Qt::QueuedConnection, Q_ARG(bool, bool(m_canvas)));
        if (!m_canvas)
            return nullptr;
    }
    if (!node)
        node = new Node(window(), m_canvas, gl);
    if (m_probing && m_probe.isValid() && m_probe.elapsed() <= 100) { // too early; but the last one before a pause counts
        if (!std::exchange(m_again, true))
            QMetaObject::invokeMethod(this, [this] { QTimer::singleShot(110, this, [this] { m_again = false; update(); }); }, Qt::QueuedConnection);
    } else if (m_probing) {
        m_probe.restart();
        node->probe = [me = QPointer<Picture>(this)](const QImage& p) { QMetaObject::invokeMethod(qApp, [me, p] { if (me) emit me->probed(p); }, Qt::QueuedConnection); };
    }
    const double scale = window()->effectiveDevicePixelRatio();
    node->sync({std::max(1, int(std::lround(width() * scale))), std::max(1, int(std::lround(height() * scale)))}, boundingRect());
    return node;
}
