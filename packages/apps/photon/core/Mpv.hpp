// libmpv as the engine: it decodes, keeps picture and sound together, and draws into our window (render API, OpenGL).
#pragma once
#include "Engine.hpp"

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

    struct Core;                                               // the handle, shared with the canvas: it ends when both are gone
    struct Link;                                               // how the canvas finds us, while we are there
  private:
    void hear();
    std::shared_ptr<Core>    m_core;
    std::shared_ptr<Link>    m_link;
    QHash<QString, QVariant> m_known;
};
