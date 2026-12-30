// Small pictures of files, shared with other apps after the thumbnail specification of freedesktop.org, and large ones
// for Quick Look. QML asks for "image://file/KIND/NAME/TIME[/PAGE]" (see url); all are made in the background.
#pragma once
#include <QQuickAsyncImageProvider>
#include <QThreadPool>

class Thumbs : public QQuickAsyncImageProvider {
  public:
    Thumbs();
    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& size) override;

    // KIND is "small", "full" or "page". Empty if there is no picture to be had of this type.
    static QString url(const QString& kind, const QString& path, const QString& mime, qint64 modified);

    static QByteArray uri(const QString& path);                // written as the others write it, else nobody finds it
    static QImage     small(const QString& path, const QString& mime, int size); // from the cache, or made and put there
    static QImage     draw(const QString& path, const QString& mime, const QSize& size);
    static QImage     page(const QString& path, int number, int width);

  private:
    QThreadPool m_pool;
};
