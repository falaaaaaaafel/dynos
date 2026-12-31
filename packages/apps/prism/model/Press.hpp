// Makes pictures of leaves, off the main thread. What is under the marks is kept for a while, so that a mark can be drawn and dragged
// without asking for the page again each time.
//
// Of a picture only what is asked for is computed: a recipe is followed from its end backwards, each step asking the one before it for the
// pixels it needs, at the size of the screen. For a small view the original is read at a half, a quarter or an eighth of its size. What goes
// into a file is computed again from the original at its full size, with sixteen bits to a part.
#pragma once
#include "Leaf.hpp"

#include <QCache>
#include <QSet>
#include <QThreadPool>
#include <QWaitCondition>
#include <atomic>
#include <optional>

class Press {
  public:
    using Stop = std::function<bool()>;
    static Press& the();
    struct Order {
        Leaf                leaf;
        QList<Mark>         prints;                            // in the space that is seen
        std::optional<Step> live;                              // the sliders, while they move: done to what is on the screen only
        double              scale = 1;                         // pixels to a unit
        QRectF              area;                              // of what is seen; empty: all
        bool                file  = false;                     // not for the window but to be kept
        bool                marks = true;
    };
    QImage picture(const Leaf& leaf, const Stop& stop = {}, bool deep = false); // the whole picture after its recipe, without marks; throws Trouble if its file is gone
    QImage bare(const Leaf& leaf, double scale, const QRectF& area, const Stop& stop = {}, bool deep = false); // a part of a page without marks, in the space of the marks
    QImage after(const Leaf& leaf, qsizetype steps, int halves, bool deep, const Stop& stop); // the picture after so many steps, in its own size: nothing is stretched to the page
    void   ready(const Leaf& leaf, double scale);             // reads now what a nearer look will need
    double finest(const Leaf& leaf);                           // the largest scale at which its original is in memory now; 0: it is not
    QImage below(const Leaf& leaf, const QRectF& area, double scale);
    QImage sheet(const Order& order, const Stop& stop = {});
    QThreadPool& pool() { return m_pool; }
    void   forget();                                           // when memory is short, and in tests
    void   rest();                                             // nobody looks: what is large goes
    qint64 large = 60'000'000;                                 // dots from which on a JPEG is saved a third at a time
    static QRect pixels(const QRectF& area, double scale);     // the ones that a part covers

  private:
    Press();
    QImage once(const QByteArray& key, const Stop& stop, const std::function<QImage()>& make); // kept in m_whole; two that want the same thing wait for one
    QImage original(const Source& s, int halves, bool deep, const Stop& stop);
    QImage third(const Source& s, const QRect& px, const Stop& stop);
    QSizeF sizeAfter(const Leaf& leaf, qsizetype steps);
    QImage made(const Leaf& leaf, qsizetype steps, double scale, const QRect& px, bool deep, const Stop& stop);
    QThreadPool                m_pool;
    QMutex                     m_lock;
    QWaitCondition             m_done;
    QSet<QByteArray>           m_busy;
    struct Third { quint64 serial = 0; int top = 0; QImage lines; } m_third;
    QCache<QByteArray, QImage> m_whole, m_parts;               // cost in kB
};
