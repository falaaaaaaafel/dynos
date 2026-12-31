// A leaf on the screen. While it is zoomed the picture that is there is stretched; as soon as it rests a sharp one takes its place.
// Of a page that is much larger than the window only what can be seen is drawn sharp, so that a plan costs no more than a letter. While the
// sliders of light move nothing is computed again: the graphics card puts them on the picture that is there.
#pragma once
#include "Folio.hpp"
#include "core/Develop.hpp"

#include <QBasicTimer>
#include <QImage>
#include <QQuickItem>

class SheetItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(Folio* folio READ folio WRITE setFolio NOTIFY folioChanged)
    Q_PROPERTY(double leaf READ leaf WRITE setLeaf NOTIFY leafChanged)
    Q_PROPERTY(double rev READ rev WRITE setRev NOTIFY revChanged) // bound to the model: another one means that it looks different
    Q_PROPERTY(QRectF view READ view WRITE setView NOTIFY viewChanged) // the part of it that can be seen, in its own pixels; empty: all
    Q_PROPERTY(bool small READ small WRITE setSmall NOTIFY smallChanged) // in a list: these wait until the large ones are done
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QString trouble READ trouble NOTIFY readyChanged)

  public:
    explicit SheetItem(QQuickItem* parent = nullptr);
    ~SheetItem() override;
    Folio*  folio() const { return m_folio; }
    void    setFolio(Folio* f);
    double  leaf() const { return double(m_leaf); }
    void    setLeaf(double id);
    double  rev() const { return m_rev; }
    void    setRev(double r);
    QRectF  view() const { return m_view; }
    void    setView(const QRectF& v);
    bool    small() const { return m_small; }
    void    setSmall(bool on);
    bool    ready() const { return !m_base.image.isNull(); }
    QString trouble() const { return m_trouble; }
    const QImage& base() const { return m_base.image; }        // for tests
    Q_INVOKABLE QVariantMap colourAt(double x, double y) const; // { colour, alpha } as it is on the screen
    bool    sharp() const;                                     // what one sees is as fine as the screen
    bool    glass() const { return m_base.raw; }

  signals:
    void folioChanged();
    void leafChanged();
    void revChanged();
    void viewChanged();
    void smallChanged();
    void readyChanged();

  protected:
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;
    void     geometryChange(const QRectF& now, const QRectF& was) override;
    void     timerEvent(QTimerEvent* e) override;
    void     itemChange(ItemChange change, const ItemChangeData& data) override;

  private:
    struct Job {
        std::atomic<bool> stopped = false;
        bool              whole   = true;
        double            scale   = 0;
    };
    struct Shown {                                             // the whole page, or a part of it over that
        QImage image, edges;
        double scale = 0;
        QRectF area;                                           // in units
        bool   stale = true, raw = false, fresh = false;       // it looks different by now; without the sliders; not yet with the graphics card
    };
    void   soon(int ms);
    void   ask();
    void   halt();
    void   changed();
    bool   byCard(const Press::Order& o) const;                // whether the sliders can be left to the graphics card
    double dots() const;
    double scale() const;                                      // pixels to a unit that would be sharp now
    bool   away() const;
    QRectF seen(const QSizeF& size) const;                     // the part in the window, in units
    QPointer<Folio>      m_folio;
    quint64              m_leaf = 0;
    double               m_rev  = 0;
    QRectF               m_view;
    bool                 m_small = false;
    QString              m_trouble;
    Shown                m_base, m_part;
    Develop::Light       m_light;                              // the sliders, for what is raw
    QSizeF               m_size;                               // of the leaf, as the base shows it
    std::shared_ptr<Job> m_job;
    bool                 m_late = false;                       // there is no hurry
    QBasicTimer          m_rest;
};

// The frames of a moving picture, one after another or one at a time.
class Reel : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(Folio* folio MEMBER m_folio NOTIFY sourceChanged)
    Q_PROPERTY(double leaf READ leaf WRITE setLeaf NOTIFY sourceChanged)
    Q_PROPERTY(int count READ count NOTIFY loaded)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY indexChanged)
    Q_PROPERTY(int ms READ ms NOTIFY indexChanged)
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged)

  public:
    explicit Reel(QQuickItem* parent = nullptr);
    double leaf() const { return double(m_leaf); }
    void   setLeaf(double id);
    int    count() const { return int(m_frames.size()); }
    int    index() const { return m_index; }
    void   setIndex(int i);
    int    ms() const { return m_index < count() ? m_frames[m_index].ms : 0; }
    bool   playing() const { return m_timer.isActive(); }
    void   setPlaying(bool on);
    QImage frame() const { return m_index < count() ? m_frames[m_index].image : QImage(); }

  signals:
    void sourceChanged();
    void loaded();
    void indexChanged();
    void playingChanged();

  protected:
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;
    void     timerEvent(QTimerEvent* e) override;

  private:
    QPointer<Folio>       m_folio;
    quint64               m_leaf = 0;
    QList<Picture::Frame> m_frames;
    int                   m_index = 0;
    QBasicTimer           m_timer;
};
