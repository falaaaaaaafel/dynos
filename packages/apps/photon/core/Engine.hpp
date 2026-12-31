// What plays a film. Its words are those of mpv: the same names of properties and commands, so that all above it is
// tested with the stand-in (Pretend.hpp) exactly as it works with the real one (Mpv.hpp).
#pragma once
#include <QImage>
#include <QObject>
#include <QSize>
#include <QVariant>
#include <functional>
#include <memory>

class Engine : public QObject {
    Q_OBJECT
  public:
    // Where the pictures go. It lives on the thread that draws the window, and may outlive the engine.
    class Canvas {
      public:
        virtual ~Canvas() = default;
        virtual void   paint(uint framebuffer, const QSize& size) = 0; // with OpenGL; the first row is the upper one
        virtual QImage paint(const QSize& size) = 0;           // without it
        virtual void   shown() {}                              // the window has been drawn, for the timing
    };
    using QObject::QObject;
    static inline std::function<Engine*(QObject*)> maker;      // set once at the start: the real one, or the stand-in

    virtual void     command(const QVariantList& words) = 0;   // returns at once
    virtual void     set(const QString& name, const QVariant& value) = 0;
    virtual QVariant get(const QString& name) const = 0;       // of what is watched: as it was said last
    virtual void     watch(const QStringList& names) = 0;
    virtual QImage   still() { return {}; }                    // the picture as it is in the film, in its full size
    virtual std::shared_ptr<Canvas> canvas(bool gl) = 0;       // there must be one before a film is opened; null if it cannot be
    virtual bool     real() const { return true; }

  signals:
    void changed(const QString& name, const QVariant& value);
    void opened();                                             // a file has begun, and what is watched is known of it
    void ended(const QString& why);                            // "eof", "stop", or what went wrong
    void redraw();                                             // there is a new picture; from any thread
};
