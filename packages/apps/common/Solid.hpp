// The part of a window that lets nothing through, for a window that is see-through elsewhere. Qt says it only of whole windows.
// The compositor draws nothing behind it, so a page beside a sidebar of glass costs no more than one without.
#pragma once
#include <QObject>
#include <QRectF>
#include <QRegion>

class QQuickWindow;

class Solid : public QObject {
    Q_OBJECT
  public:
    static Solid* of(QQuickWindow* window);                    // the one of this window; it goes with it
    void          set(const QRectF& part);

  private:
    explicit Solid(QQuickWindow* window);
    void          tell();                                      // while a picture is made, so both arrive together
    QQuickWindow* m_window;
    QRegion       m_part, m_told;
    void*         m_surface = nullptr;
};
