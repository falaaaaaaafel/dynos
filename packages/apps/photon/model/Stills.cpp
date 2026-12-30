#include "Stills.hpp"
#include "Facts.hpp"
#include "Light.hpp"

#include <QUrl>
#include <cmath>

Fetcher::Fetcher(QObject* parent) : QObject(parent) { m_door->fetcher = this; }
Fetcher::~Fetcher() {
    const std::lock_guard hold(m_door->guard);
    m_door->fetcher = nullptr;
}
bool Fetcher::Door::tell(std::function<void(Fetcher*)> what) {
    const std::lock_guard hold(guard);                         // it cannot go while it is spoken to
    return fetcher && QMetaObject::invokeMethod(fetcher, [what = std::move(what), f = fetcher] { what(f); }, Qt::QueuedConnection);
}

Call Fetcher::call(const QString& path, double at, int high, bool exact) {
    QStringList a{"-nostdin", "-v", "error"};
    if (!exact)                                                // the last picture that stands by itself before it is near enough, and fast
        a << "-skip_frame" << "nokey" << "-noaccurate_seek";
    a << "-ss" << QString::number(std::max(0., at), 'f', 3);
    a += Input::of(path);
    // Its time is then before the start: at a constant rate it would be thrown away, and the one after it, if any, be shown.
    a << "-map" << "0:v:0" << "-frames:v" << "1" << "-fps_mode" << "passthrough" << "-vf" << (high > 0 ? QStringLiteral("scale=trunc(dar*%1/2)*2:%1:flags=fast_bilinear,").arg(high) : QString()) + "format=bgr24";
    a << "-c:v" << "bmp" << "-f" << "image2pipe" << "pipe:1";
    return {"ffmpeg", a, {}, true};
}

int Fetcher::want(const QString& path, double at, int high, bool exact, std::function<void(const QImage&)> then) {
    const int id = ++m_ids;
    if (const auto* have = m_cache.object(QStringLiteral("%1/%2/%3").arg(high).arg(at).arg(path))) {
        const auto picture = *have;
        QMetaObject::invokeMethod(this, [then, picture] { then(picture); }, Qt::QueuedConnection);
        return id;
    }
    m_waiting << Wish{id, path, at, high, exact, std::move(then)};
    next();
    return id;
}
void Fetcher::drop(int wish) {
    m_waiting.removeIf([wish](const Wish& w) { return w.id == wish; });
    if (auto* tool = m_working.value(wish))
        tool->stop();
}
void Fetcher::next() {
    while (m_working.size() < 2 && !m_waiting.isEmpty()) {
        const auto w    = m_waiting.takeLast();                // the newest wish is where the hand is now
        auto*      tool = new Tool(this);
        auto       data = std::make_shared<QByteArray>();
        m_working[w.id] = tool;
        connect(tool, &Tool::data, this, [data](const QByteArray& more) { if (data->size() < 256 << 20) *data += more; });
        connect(tool, &Tool::done, this, [this, tool, data, w](const QString&) {
            const auto picture = QImage::fromData(*data, "BMP");
            if (!picture.isNull())
                m_cache.insert(QStringLiteral("%1/%2/%3").arg(w.high).arg(w.at).arg(w.path), new QImage(picture), int(picture.sizeInBytes() >> 10) + 1);
            m_working.remove(w.id);
            tool->deleteLater();
            if (!tool->stopped())
                w.then(picture);
            next();
        });
        tool->start(call(w.path, w.at, w.high, w.exact));
    }
}

void Fetcher::bars(const QString& path, double length, int turn, std::function<void(const QRectF&)> then) {
    auto all  = std::make_shared<QList<QImage>>();
    auto left = std::make_shared<int>(6);
    for (int i = 0; i < 6; ++i)                                // dark scenes hide the edge: one bright picture is enough
        want(path, length * (i + 0.7) / 6.5, 0, false, [=](const QImage& p) {
            if (!p.isNull())
                *all << (turn ? p.transformed(QTransform().rotate(turn)) : p);
            if (--*left)
                return;
            const auto r = Light::within(*all);
            then(r.isEmpty() || all->isEmpty() ? QRectF() : QRectF(double(r.x()) / all->first().width(), double(r.y()) / all->first().height(), double(r.width()) / all->first().width(), double(r.height()) / all->first().height()));
        });
}

namespace {
    class Response : public QQuickImageResponse {
      public:
        // Qt lets us go as soon as we have said that we are finished, and may still ask to stop: so what is between the
        // threads belongs to neither. It is touched in the main thread only; once the fetcher is gone, in ours only.
        struct Link { Response* who; int wish = 0; };
        Response(std::shared_ptr<Fetcher::Door> door, const QString& path, double at, int high) : m_door(std::move(door)), m_link(std::make_shared<Link>(Link{this})) {
            if (!m_door->tell([path, at, high, link = m_link](Fetcher* f) {
                    if (link->who)
                        link->wish = f->want(path, at, high, false, [link](const QImage& p) { finish(link, p); });
                }))
                QMetaObject::invokeMethod(this, [link = m_link] { finish(link, {}); }, Qt::QueuedConnection);
        }
        QQuickTextureFactory* textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_picture); }
        QString               errorString() const override { return m_picture.isNull() ? QStringLiteral("no picture") : QString(); }
        void cancel() override {                               // from the thread that loads pictures
            if (!m_door->tell([link = m_link](Fetcher* f) {
                    if (!link->who)
                        return;
                    f->drop(link->wish);
                    finish(link, {});
                }))
                finish(m_link, {});
        }

      private:
        static void finish(const std::shared_ptr<Link>& link, const QImage& p) {
            if (auto* me = std::exchange(link->who, nullptr))
                me->m_picture = p, emit me->finished();
        }
        std::shared_ptr<Fetcher::Door> m_door;
        std::shared_ptr<Link>          m_link;
        QImage                         m_picture;
    };
}
QQuickImageResponse* Stills::requestImageResponse(const QString& id, const QSize&) {
    return new Response(m_door, QUrl::fromPercentEncoding(id.section('/', 2).toUtf8()), id.section('/', 1, 1).toDouble(), std::clamp(id.section('/', 0, 0).toInt(), 16, 1080));
}
QString Stills::address(const QString& path, double at, int high) { return QStringLiteral("image://still/%1/%2/").arg(high).arg(QString::number(at, 'f', 2)) + QString::fromLatin1(QUrl::toPercentEncoding(path)); }
