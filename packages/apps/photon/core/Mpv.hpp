// libmpv as the engine: it decodes, keeps picture and sound together, and draws into our window (render API, OpenGL).
#pragma once
#include "Engine.hpp"
#include <QHash>

struct mpv_handle;

class Mpv : public Engine {
    Q_OBJECT
  public:
    explicit Mpv(QObject* parent = nullptr);
    ~Mpv() override;
    bool     works() const { return bool(m_core); }
    void     command(const QVariantList& words) override;
    void     set(const QString& name, const QVariant& value) override;
    QVariant get(const QString& name) const override { return m_known.value(name); }
    void     watch(const QStringList& names) override;
    QImage   still() override;
    std::shared_ptr<Canvas> canvas(bool gl) override;
    QStringList refusals;                                      // what mpv would not do, and why, and what it says itself; the last of it
    static inline const char* tells = "error";                 // how much it says; tests want more

    struct Core;                                               // the handle, shared with the canvas: it ends when both are gone
    struct Link;                                               // how the canvas finds us, while we are there
  private:
    void hear();
    void refuse(const QString& what, const char* why);
    quint64 ask(const QString& what) { return m_asks.insert(++m_asked, what), m_asked; }
    quint64                  m_asked = 0;
    QHash<quint64, QString>  m_asks;                           // until it has answered
    QHash<quint64, QString>  m_facts;                          // what is still asked of a file that has begun
    QStringList              m_watched;
    std::shared_ptr<Core>    m_core;
    std::shared_ptr<Link>    m_link;
    QHash<QString, QVariant> m_known;
};
