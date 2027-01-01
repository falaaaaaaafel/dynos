// Cuts the four round corners out of an item, so that the glass behind the window is seen there. Qt can only clip to a box, or
// draw the whole item into a picture of its own and mask it, which takes megabytes. Here four small squares take away what was
// drawn below them, and nothing is kept.
#pragma once
#include <QQuickItem>

class Cut : public QQuickItem {
    Q_OBJECT
  public:
    static Cut* of(QQuickItem* page);                          // the one of this item; it lies on top of all that is in it
    void        setRadius(double radius);                      // 0: nothing is cut. Bent like every corner of dynOS (look/Corner.js)

  protected:
    QSGNode*    updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;

  private:
    explicit Cut(QQuickItem* page);
    double      m_radius = 0;
};
