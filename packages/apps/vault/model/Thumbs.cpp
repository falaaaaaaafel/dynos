#include "Thumbs.hpp"
#include "../core/Homes.hpp"
#include "../core/Tools.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <atomic>

namespace {
    // Apps for other systems carry their picture in them, and dynos-app knows where.
    bool elsewhere(const QString& mime) { return mime == "application/vnd.microsoft.portable-executable" || mime == "application/x-ms-dos-executable" || mime == "application/x-msdownload" || mime == "application/x-ms-shortcut" || mime == "application/vnd.android.package-archive" || mime == "application/x-apple-app"; }
    QString typeOf(const QString& path) { return path.endsWith(".app", Qt::CaseInsensitive) && QFileInfo(path).isDir() ? QStringLiteral("application/x-apple-app") : QMimeDatabase().mimeTypeForFile(path).name(); }
    QImage fitted(const QImage& image, const QSize& size) {
        return image.isNull() || !size.isValid() || (image.width() <= size.width() && image.height() <= size.height()) ? image : image.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    QImage by(const Tools::Call& call, const QString& result) { // a program makes the picture
        Watch alone;
        try { Tools::run(call, alone); } catch (const Trouble&) { return {}; }
        return QImage(result);
    }

    class Response : public QQuickImageResponse {
      public:
        std::shared_ptr<std::atomic<bool>> unwanted = std::make_shared<std::atomic<bool>>(false); // scrolled away in the meantime
        QImage                             image;
        QQuickTextureFactory* textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(image); }
        void                  cancel() override { *unwanted = true; }
    };
}

Thumbs::Thumbs() {
    m_pool.setMaxThreadCount(2);                               // the rest of the computer has other things to do
    m_pool.setThreadPriority(QThread::LowPriority);
}

QString Thumbs::url(const QString& kind, const QString& path, const QString& mime, qint64 modified) {
    static const bool films = Tools::missing({"ffmpeg"}).isEmpty(), papers = Tools::missing({"pdftoppm"}).isEmpty(), apps = Tools::missing({"dynos-app"}).isEmpty();
    if (!mime.startsWith("image/") && !(films && mime.startsWith("video/") && kind != "page") && !(papers && mime == "application/pdf") && !(apps && kind != "page" && elsewhere(mime)))
        return {};
    return QStringLiteral("image://file/%1/%2/%3").arg(kind, QString::fromLatin1(path.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals))).arg(modified);
}

QQuickImageResponse* Thumbs::requestImageResponse(const QString& id, const QSize& size) {
    auto*      response = new Response;
    const auto part     = id.split('/');
    m_pool.start([response, unwanted = response->unwanted, part, size] {
        if (!*unwanted) {
            const auto path = QString::fromUtf8(QByteArray::fromBase64(part.value(1).toLatin1(), QByteArray::Base64UrlEncoding));
            const auto mime = typeOf(path);
            const int  wide = qMax(size.width(), size.height());
            response->image = part[0] == "page" ? page(path, part.value(3).toInt(), size.width() > 0 ? size.width() : 1000) : part[0] == "full" ? draw(path, mime, size) : small(path, mime, wide > 0 ? wide : 256);
        }
        emit response->finished();
    });
    return response;
}

// ---- the shared cache --------------------------------------------------------------------------------------------------
QByteArray Thumbs::uri(const QString& path) { return "file://" + path.toUtf8().toPercentEncoding("/!$&'()*+,:=@"); }

QImage Thumbs::small(const QString& path, const QString& mime, int size) {
    const auto root = Homes::cache() + "/thumbnails";
    if (path.startsWith(root + '/'))                           // a picture of a picture of a picture...
        return QImage(path);
    const auto    name  = uri(path);
    const QString file  = QString::fromLatin1(QCryptographicHash::hash(name, QCryptographicHash::Md5).toHex()) + ".png";
    const auto    time  = QString::number(QFileInfo(path).lastModified().toSecsSinceEpoch());
    const auto    kept  = [&](const QString& at) {              // QImageReader could tell sooner, but stumbles over the "::"
        const QImage image(at);
        return image.text("Thumb::MTime") == time ? image : QImage();
    };
    const std::pair<int, const char*> sizes[] = {{128, "normal"}, {256, "large"}, {512, "x-large"}, {1024, "xx-large"}};
    const auto [edge, folder] = *std::find_if(std::begin(sizes), std::end(sizes) - 1, [&](const auto& s) { return s.first >= size; });
    const QString at = root + '/' + folder + '/' + file, failed = root + "/fail/dynos-vault/" + file;
    if (const auto image = kept(at); !image.isNull())
        return image;
    if (!kept(failed).isNull())
        return {};
    auto       image = fitted(draw(path, mime, {edge, edge}), {edge, edge});
    const bool made  = !image.isNull();
    if (!made) {
        image = QImage(1, 1, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
    }
    auto marked = image;
    marked.setText("Thumb::URI", QString::fromLatin1(name));
    marked.setText("Thumb::MTime", time);
    marked.setText("Software", "dynOS Vault");
    const auto to = made ? at : failed, part = to + '.' + QString::number(QCoreApplication::applicationPid()) + QString::number(quintptr(QThread::currentThreadId()));
    QDir().mkpath(QFileInfo(to).path());
    for (const auto& dir : {root, QFileInfo(to).path()})
        QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    if (marked.save(part, "PNG") && QFile::setPermissions(part, QFile::ReadOwner | QFile::WriteOwner) && ::rename(part.toUtf8(), to.toUtf8()) == 0) {}
    else
        QFile::remove(part);
    return made ? image : QImage();
}

// ---- making them ---------------------------------------------------------------------------------------------------------
QImage Thumbs::draw(const QString& path, const QString& mime, const QSize& size) {
    if (mime == "application/pdf")
        return page(path, 1, size.width() > 0 ? size.width() : 1000);
    const QString ending = QFileInfo(path).suffix().toLower().remove(QRegularExpression("[^a-z0-9]"));
    try {
        if (elsewhere(mime)) {
            const QTemporaryDir own;
            return fitted(by({"dynos-app", {"icon", path, own.filePath("out.png")}}, own.filePath("out.png")), size);
        }
        if (mime.startsWith("video/")) {
            const Tools::Alias alias(path, ending);
            const auto         out = alias.beside("out.png");
            for (const auto* start : {"3", "0"}) {             // the first pictures are often black; a short one has no others
                const auto image = by({"ffmpeg", {"-v", "error", "-nostdin", "-protocol_whitelist", "file,pipe", "-ss", start, "-i", alias.path(), "-frames:v", "1", "-vf", "thumbnail=24", "-y", out}}, out);
                if (!image.isNull())
                    return fitted(image, size);
            }
            return {};
        }
        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (const auto whole = reader.size(); whole.isValid() && size.isValid() && (whole.width() > size.width() || whole.height() > size.height() || mime.startsWith("image/svg"))) {
            const bool turned = reader.transformation() & QImageIOHandler::TransformationRotate90;
            reader.setScaledSize(whole.scaled(turned ? size.transposed() : size, Qt::KeepAspectRatio));
        }
        if (auto image = reader.read(); !image.isNull())
            return image;
        const Tools::Alias alias(path, ending);                // a format that Qt does not know here
        const auto         out = alias.beside("out.png");
        QStringList        a{alias.path() + "[0]", "-auto-orient"};
        if (size.isValid())
            a << "-thumbnail" << QStringLiteral("%1x%2>").arg(size.width()).arg(size.height());
        return by({"magick", a << out}, out);
    } catch (const Trouble&) {
        return {};
    }
}

QImage Thumbs::page(const QString& path, int number, int width) {
    try {
        const Tools::Alias alias(path, "pdf");
        const auto         n = QString::number(qMax(1, number));
        return by({"pdftoppm", {"-f", n, "-l", n, "-singlefile", "-scale-to-x", QString::number(width), "-scale-to-y", "-1", "-png", alias.path(), alias.beside("out")}}, alias.beside("out.png"));
    } catch (const Trouble&) {
        return {};
    }
}
