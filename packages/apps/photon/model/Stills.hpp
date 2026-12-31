// Single pictures out of a film, for the scrubber and the clips: image://still/HEIGHT/SECONDS/PATH. ffmpeg fetches each;
// not more than two at a time, and what nobody waits for any more is not fetched.
#pragma once
#include "Tool.hpp"
#include <QCache>
#include <QImage>
#include <QQuickAsyncImageProvider>
#include <functional>
#include <memory>
#include <mutex>

class Fetcher : public QObject {                               // lives in the main thread
    Q_OBJECT
  public:
    // The way to it from other threads. It closes when the fetcher goes, which may be before those threads do.
    struct Door {
        std::mutex guard;
        Fetcher*   fetcher = nullptr;
        bool       tell(std::function<void(Fetcher*)> what);   // in the main thread, later; false: nobody is there
    };
    explicit Fetcher(QObject* parent = nullptr);
    ~Fetcher() override;
    std::shared_ptr<Door> door() const { return m_door; }
    static Call call(const QString& path, double at, int high, bool exact);
    int         want(const QString& path, double at, int high, bool exact, std::function<void(const QImage&)> then); // the number of the wish
    void        drop(int wish);
    // The part of a film without its black bars, as shares; {} if there are none.
    void        bars(const QString& path, double length, int turn, std::function<void(const QRectF&)> then);

  private:
    struct Wish { int id; QString path; double at; int high; bool exact; std::function<void(const QImage&)> then; };
    void next();
    std::shared_ptr<Door>   m_door = std::make_shared<Door>();
    QList<Wish>             m_waiting;
    QHash<int, Tool*>       m_working;
    QCache<QString, QImage> m_cache{48 << 10};                 // in KB
    int                     m_ids = 0;
};

class Stills : public QQuickAsyncImageProvider {
  public:
    explicit Stills(Fetcher* fetcher) : m_door(fetcher->door()) {}
    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& size) override;
    static QString       address(const QString& path, double at, int high); // what stands in `source`

  private:
    std::shared_ptr<Fetcher::Door> m_door;
};
