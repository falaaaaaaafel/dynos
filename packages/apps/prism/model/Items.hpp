// Smaller things that are drawn on the screen: the glass that lies on a page, what is chosen of a picture, ink, curves of light.
#pragma once
#include "Folio.hpp"
#include "core/Lens.hpp"

#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickAsyncImageProvider>

// Something that is worked out in a thread and then painted. Only the newest wish is answered.
class Slow : public QQuickPaintedItem {
    Q_OBJECT
  public:
    explicit Slow(QQuickItem* parent = nullptr);
    ~Slow() override;

  protected:
    using Stop = std::function<bool()>;
    void         want(std::function<QImage(const Stop&)> make);
    virtual void got(const QImage& image) { m_image = image; update(); }
    double       dots() const;
    QImage       m_image;

  private:
    void run(std::function<QImage(const Stop&)> make);
    std::shared_ptr<std::atomic<bool>>   m_job;
    std::function<QImage(const Stop&)>   m_next;
};

// A lens over the page: what one sees in it follows from the way of the light, see Lens.
class LoupeItem : public Slow {
    Q_OBJECT
    Q_PROPERTY(Folio* folio MEMBER m_folio WRITE setFolio NOTIFY changed)
    Q_PROPERTY(double leaf MEMBER m_leaf WRITE setLeaf NOTIFY changed)
    Q_PROPERTY(QPointF at MEMBER m_at WRITE setAt NOTIFY changed) // in the space of the leaf as it is seen
    Q_PROPERTY(double zoom MEMBER m_zoom WRITE setZoom NOTIFY changed) // pixels to a unit
    Q_PROPERTY(double power MEMBER m_power WRITE setPower NOTIFY changed)

  public:
    explicit LoupeItem(QQuickItem* parent = nullptr) : Slow(parent) {}
    void setFolio(Folio* f) { m_folio = f; again(); }
    void setLeaf(double v) { m_leaf = v; m_patch = {}; again(); }
    void setAt(const QPointF& p) { m_at = p; again(); }
    void setZoom(double v) { m_zoom = v; m_patch = {}; again(); }
    void setPower(double v) { m_power = v; m_patch = {}; again(); }
    void paint(QPainter* p) override;

  signals:
    void changed();

  protected:
    void got(const QImage& image) override;

  private:
    void   again();
    double reach() const { return width() / 2 / std::max(1e-6, m_zoom) * m_lens.reach(); } // how far from its middle it shows anything, in units
    QPointer<Folio> m_folio;
    double          m_leaf = 0, m_zoom = 1, m_power = 2;
    QPointF         m_at;
    Lens            m_lens{2};
    QImage          m_patch;                                   // the page around, more than is seen now: it is moved about in this
    QRectF          m_patchArea, m_asked;
    double          m_patchScale = 1;
};

// What is chosen of a picture: its outline, and for the magic wand the pixels themselves.
class AreaItem : public Slow {
    Q_OBJECT
    Q_PROPERTY(Folio* folio MEMBER m_folio NOTIFY changed)
    Q_PROPERTY(QVariantMap area MEMBER m_area WRITE setArea NOTIFY changed)
    Q_PROPERTY(QColor tint MEMBER m_tint NOTIFY changed)

  public:
    explicit AreaItem(QQuickItem* parent = nullptr) : Slow(parent) {}
    void setArea(const QVariantMap& a);
    void paint(QPainter* p) override;

  signals:
    void changed();

  private:
    QPointer<Folio> m_folio;
    QVariantMap     m_area;
    QColor          m_tint{"#0a84ff"};
};

// A signature, or a line that is being drawn.
class InkItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantMap ink MEMBER m_ink WRITE setInk NOTIFY changed) // { points: [QPointF of 0..1; (-1, -1) between strokes], wide, image }
    Q_PROPERTY(QVariantList strokes MEMBER m_strokes WRITE setStrokes NOTIFY changed) // or as it is drawn, in pixels: [[x, y, x, y, ...], ...]
    Q_PROPERTY(QColor colour MEMBER m_colour WRITE setColour NOTIFY changed)

  public:
    explicit InkItem(QQuickItem* parent = nullptr) : QQuickPaintedItem(parent) { setAntialiasing(true); }
    void setInk(const QVariantMap& i) { m_ink = i; update(); emit changed(); }
    void setStrokes(const QVariantList& s) { m_strokes = s; update(); emit changed(); }
    void setColour(const QColor& c) { m_colour = c; update(); emit changed(); }
    void paint(QPainter* p) override;

  signals:
    void changed();

  private:
    QVariantMap  m_ink;
    QVariantList m_strokes;
    QColor       m_colour{"#1d1d1f"};
};

// Where two pictures differ.
class DiffItem : public Slow {
    Q_OBJECT
    Q_PROPERTY(Folio* folio MEMBER m_folio NOTIFY changed)
    Q_PROPERTY(Folio* other MEMBER m_other NOTIFY changed)
    Q_PROPERTY(double leaf MEMBER m_leaf NOTIFY changed)
    Q_PROPERTY(double against MEMBER m_with NOTIFY changed)

  public:
    explicit DiffItem(QQuickItem* parent = nullptr);
    void paint(QPainter* p) override;

  signals:
    void changed();

  private:
    void            again();
    QPointer<Folio> m_folio, m_other;
    double          m_leaf = 0, m_with = 0;
};

// How much of a picture is how bright. Each colour is a hill; where they overlap, light adds up.
class HillItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantMap counts MEMBER m_counts WRITE setCounts NOTIFY changed)
    Q_PROPERTY(bool dark MEMBER m_dark WRITE setDark NOTIFY changed)

  public:
    explicit HillItem(QQuickItem* parent = nullptr) : QQuickPaintedItem(parent) { setAntialiasing(true); }
    void setCounts(const QVariantMap& c) { m_counts = c; update(); emit changed(); }
    void setDark(bool on) { m_dark = on; update(); emit changed(); }
    void paint(QPainter* p) override;

  signals:
    void changed();

  private:
    QVariantMap m_counts;
    bool        m_dark = false;
};

// Small pictures of files that were open before: image://prism/PATH
class Small : public QQuickAsyncImageProvider {
  public:
    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& size) override;
};
