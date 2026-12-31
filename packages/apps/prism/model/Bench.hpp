// The hands: what a press, a move and a release do with the tool that is in them. All places are those of the page as it is seen, in its
// units; `unit` is how many of them a pixel of the screen is, so that a handle is as easy to take on a map as on a stamp.
#pragma once
#include "Folio.hpp"

#include <QObject>
#include <QPointer>

class Bench : public QObject {
    Q_OBJECT
    Q_PROPERTY(Folio* folio READ folio WRITE setFolio NOTIFY folioChanged)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged) // "": to choose; the names of the marks; "sketch", "area-rect", "area-oval", "area-lasso", "area-wand"
    Q_PROPERTY(QVariantMap style READ style NOTIFY styleChanged)        // of what is chosen, or of the tool
    Q_PROPERTY(double leaf READ leaf NOTIFY changed)           // where something is chosen
    Q_PROPERTY(int chosen READ chosen NOTIFY changed)          // how many
    Q_PROPERTY(QString kind READ kind NOTIFY changed)          // of what is chosen: "" for several kinds
    Q_PROPERTY(QVariantList handles READ handles NOTIFY changed) // [{ x, y, shape }]
    Q_PROPERTY(QVariantMap frame READ frame NOTIFY changed)    // { x, y, width, height, turn }
    Q_PROPERTY(QVariantList guides READ guides NOTIFY changed) // [{ x1, y1, x2, y2 }]
    Q_PROPERTY(QVariantMap band READ band NOTIFY changed)      // a box that is drawn around things
    Q_PROPERTY(QString readout READ readout NOTIFY changed)    // the numbers of what is being drawn
    Q_PROPERTY(QVariantMap editing READ editing NOTIFY editingChanged) // words that are being typed
    Q_PROPERTY(bool hasText READ hasText NOTIFY textChanged)
    Q_PROPERTY(QVariantMap area READ area NOTIFY areaChanged)  // of pixels: { kind, points | seed, tolerance, joined, opposite, leaf }
    Q_PROPERTY(QVariantMap measure READ measure NOTIFY measureChanged) // { unit, per, known }
    Q_PROPERTY(bool busy READ busy NOTIFY changed)             // something is in the hand
    Q_PROPERTY(bool mayPaste READ mayPaste NOTIFY pasteChanged)
    Q_PROPERTY(QString author MEMBER m_author NOTIFY changed)  // stands at new notes; empty: nobody

  public:
    explicit Bench(QObject* parent = nullptr);
    Folio*       folio() const { return m_folio; }
    void         setFolio(Folio* f);
    QString      tool() const { return m_tool; }
    void         setTool(const QString& t);
    QVariantMap  style() const;
    double       leaf() const { return double(m_leaf); }
    int          chosen() const { return int(m_chosen.size()); }
    QString      kind() const;
    QVariantList handles() const;
    QVariantMap  frame() const;
    QVariantList guides() const { return m_guides; }
    QVariantMap  band() const;
    QString      readout() const { return m_readout; }
    QVariantMap  editing() const;
    bool         hasText() const { return m_text.from.leaf && (m_text.from.leaf != m_text.to.leaf || m_text.from.at != m_text.to.at); }
    QVariantMap  area() const { return m_area; }
    QVariantMap  measure() const;
    bool         busy() const { return m_act != Nothing; }
    bool         mayPaste() const;

    enum Hold { Shift = 1, Option = 2, Command = 4 };
    // What a press begins: "pull", "move", "words", "draw", "band", "edit", "click" (done already) or "" (nothing here: the page may be pushed)
    Q_INVOKABLE QString press(double leaf, double x, double y, double unit, int holds, int clicks);
    Q_INVOKABLE void    drag(double leaf, double x, double y, double unit, int holds, double ms = 0);
    Q_INVOKABLE void    release(double leaf, double x, double y, double unit, int holds);
    Q_INVOKABLE void    cancel();                              // Escape: first what is in the hand, then what is chosen, then the tool
    Q_INVOKABLE QString over(double leaf, double x, double y, double unit); // for the pointer: "text", "move", "size", "turn", "cross", "point", ""
    Q_INVOKABLE void    follow(double leaf, double x, double y, double unit); // the pointer without a button: the second arm of an angle

    Q_INVOKABLE void setStyle(const QString& what, const QVariant& value);
    Q_INVOKABLE QVariantMap styles() const;                    // of all tools, to be kept
    Q_INVOKABLE void        restyle(const QVariantMap& all);

    Q_INVOKABLE void choose(double leaf, const QVariantList& marks);
    Q_INVOKABLE void chooseAll(double leaf);
    Q_INVOKABLE bool has(double mark) const { return m_chosen.contains(quint64(mark)); }
    Q_INVOKABLE void letGo();
    Q_INVOKABLE void remove();
    Q_INVOKABLE void duplicate();
    Q_INVOKABLE void nudge(double dx, double dy);
    Q_INVOKABLE void order(const QString& where);              // "front", "back", "up", "down"
    Q_INVOKABLE void align(const QString& how);                // "left", "middle", "right", "top", "centre", "bottom", "across", "down"
    Q_INVOKABLE void group(bool on);
    Q_INVOKABLE void copy();                                   // marks or words
    Q_INVOKABLE void cut();
    Q_INVOKABLE void paste(double leaf, double x, double y);
    Q_INVOKABLE void place(double leaf, const QImage& image, double x, double y);
    Q_INVOKABLE void put(double leaf, const QString& kind, const QRectF& box); // from the menu, without drawing
    Q_INVOKABLE void sign(double leaf, const QVariantMap& signature, double x, double y);
    Q_INVOKABLE void setSignature(const QVariantMap& signature) { m_signature = signature; } // the one that a click puts down

    Q_INVOKABLE void type(const QString& text);                // while it is typed
    Q_INVOKABLE void endTyping(bool keep = true);
    Q_INVOKABLE void edit();                                   // the words of what is chosen

    Q_INVOKABLE QVariantList textMarks(double leaf) const;     // boxes of the chosen words, as they are seen
    Q_INVOKABLE QString      text() const;
    Q_INVOKABLE void         allText();
    Q_INVOKABLE void         noText();
    Q_INVOKABLE void         markText(const QString& kind);    // "highlight", "underline", "strike", "redact" on the chosen words

    Q_INVOKABLE void setArea(const QVariantMap& area);
    Q_INVOKABLE void calibrate(double length, const QString& unit); // the line that is chosen is this long
    Q_INVOKABLE void uncalibrate();
    static QString   kindOf(const QVariantMap& signature);

  signals:
    void folioChanged();
    void toolChanged();
    void styleChanged();
    void changed();
    void editingChanged();
    void textChanged();
    void areaChanged();
    void measureChanged();
    void pasteChanged();
    void wanted(const QString& what);                          // "signature": there is none yet

  private:
    enum Act { Nothing, Drawing, Moving, Pulling, Banding, Wording, Arming, Areaing };
    struct Spot { quint64 leaf = 0; int at = 0; };
    QTransform  way() const;                                   // of the leaf that is worked on
    void        begin(quint64 leaf);                           // takes its marks into the hand, as they are seen
    void        show();                                        // puts what is in the hand on the page
    void        commit(const QString& name, const QString& merge = {});
    QList<int>  picked() const;                                // places of the chosen ones in m_hand
    Mark        fresh(Mark::Kind kind) const;
    void        told(Mark& m) const;                           // the numbers of a measured line
    QPointF     snapped(const QRectF& box, double unit, bool across, bool down); // how far it has to go to be in line with others
    QString     tellSize(const Mark& m) const;
    void        startTyping(int i, bool isNew);
    std::optional<QRectF> boxAround(quint64 leaf, const QPointF& p) const; // a box or a line printed on a page, for ticks and words
    std::optional<QRectF> lineBelow(quint64 leaf, const QPointF& p) const;
    std::pair<Spot, Spot> inOrder() const;
    void        setText(Spot from, Spot to);

    QPointer<Folio>          m_folio;
    QString                  m_tool, m_author;
    QHash<QString, QVariantMap> m_styles;
    quint64                  m_leaf = 0;
    QSet<quint64>            m_chosen;
    Act                      m_act = Nothing;
    QList<Mark>              m_before, m_hand;                 // the marks of the leaf as they are seen: before, and now
    Mark                     m_new;                            // what is being drawn
    bool                     m_drawing = false;
    int                      m_handle  = -1;
    QPointF                  m_from, m_last;
    bool                     m_went = false;
    double                   m_unit = 1;
    QVariantList             m_guides;
    QRectF                   m_band;
    QString                  m_readout;
    struct { Spot from, to; int step = 1; std::pair<int, int> first; } m_text;
    quint64                  m_typing = 0;
    bool                     m_typingNew = false;
    QString                  m_typed;
    QVariantMap              m_area, m_signature;
    double                   m_per = 0;                        // set by hand; 0: as the file says
    QString                  m_measureUnit;
};
