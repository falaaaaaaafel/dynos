// Shows what the engine draws. With OpenGL the engine draws into a texture of ours, before the window itself is drawn;
// without it, pictures come through memory. Nothing is drawn while nothing changes.
#pragma once
#include "Engine.hpp"
#include <QElapsedTimer>
#include <QPointer>
#include <QQuickItem>

class Player;

class Picture : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(Player* player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool probing MEMBER m_probing NOTIFY probingChanged) // small copies are wanted, for the scopes
  public:
    explicit Picture(QQuickItem* parent = nullptr);
    ~Picture() override;
    Player* player() const { return m_player; }
    void    setPlayer(Player* p);
    static constexpr QSize SMALL{320, 180};                    // at most

  signals:
    void playerChanged();
    void probingChanged();
    void probed(const QImage& picture);                        // at most ten in a second

  protected:
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;
    void     geometryChange(const QRectF& now, const QRectF& before) override;
    void     itemChange(ItemChange change, const ItemChangeData& data) override;
    void     releaseResources() override;

  private:
    QPointer<Player>                m_player;
    std::shared_ptr<Engine::Canvas> m_canvas;                  // of the thread that draws
    QMetaObject::Connection         m_redraw, m_ends;
    bool                            m_probing = false, m_told = false, m_again = false;
    QElapsedTimer                   m_probe;
};
