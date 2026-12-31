// Keeps the screen on while a film is played, by the protocol of Wayland for it (idle-inhibit): the screen may sleep
// again as soon as the window is hidden, or gone. Elsewhere it does nothing.
#pragma once
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <memory>

class Awake : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQuickWindow* window MEMBER m_window WRITE setWindow NOTIFY changed)
    Q_PROPERTY(bool on MEMBER m_on WRITE setOn NOTIFY changed)
    Q_PROPERTY(bool holds READ holds NOTIFY changed)           // the compositor has been asked
  public:
    explicit Awake(QObject* parent = nullptr);
    ~Awake() override;
    void setWindow(QQuickWindow* w);
    void setOn(bool on);
    bool holds() const { return bool(m_hold); }
    struct Hold;

  signals:
    void changed();

  private:
    void                   decide();
    QPointer<QQuickWindow> m_window;
    bool                   m_on = false;
    std::unique_ptr<Hold>  m_hold;
};
