// A stand-in for mpv: it answers as mpv does and draws simple pictures, but reads no film. It is for the tests, and for
// a computer without libmpv. A "film" is a small JSON file: {"length": 120, "wide": 1920, "high": 1080, "rate": 25,
// "tracks": […], "chapters": […]}; what is left out has these values.
#pragma once
#include "Engine.hpp"
#include <QElapsedTimer>
#include <QTimer>

class Pretend : public Engine {
    Q_OBJECT
  public:
    explicit Pretend(QObject* parent = nullptr);
    void     command(const QVariantList& words) override;
    void     set(const QString& name, const QVariant& value) override;
    QVariant get(const QString& name) const override { return m_values.value(name); }
    void     watch(const QStringList& names) override;
    QImage   still() override { return draw({m_wide, m_high}); }
    std::shared_ptr<Canvas> canvas(bool gl) override;
    bool     real() const override { return false; }

    void     pass(double seconds);                             // time goes by, without waiting for it
    QImage   draw(const QSize& size) const;
    QList<QVariantList> asked;                                 // all commands so far, for the tests
    QHash<QString, QVariant> wanted;                           // all that was set
    static inline QString    scenery;                          // a picture to show, in place of a test card
    static inline bool       plain = false;                    // one colour, at no cost: where the interface alone is measured

  private:
    void     say(const QString& name, const QVariant& value);
    void     load(const QString& what);
    void     go(double to);
    void     tick();
    QHash<QString, QVariant> m_values;
    QTimer                   m_timer;
    QElapsedTimer            m_clock;
    QImage                   m_scenery;
    double                   m_at = 0, m_length = 0, m_rate = 25;
    int                      m_wide = 1920, m_high = 1080;
    bool                     m_loaded = false;
    QVariantList             m_later;                          // a file that is asked for
};
