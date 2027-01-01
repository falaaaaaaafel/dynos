// The page of a terminal as an item of a window: it shows a Session, takes the keyboard and the pointer, and knows
// where the text stands. How it moves is not decided here: QML gives `position`, and flies the cursor.
#pragma once
#include "Page.hpp"
#include "Pick.hpp"
#include "Session.hpp"
#include <QBasicTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QQuickItem>

class Term : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(Session* session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(QString family MEMBER m_family WRITE setFamily NOTIFY fontChanged)
    Q_PROPERTY(double size MEMBER m_size WRITE setSize NOTIFY fontChanged)
    Q_PROPERTY(double spacing MEMBER m_spacing WRITE setSpacing NOTIFY fontChanged) // of the lines: 1 as the font has it
    Q_PROPERTY(QVariantMap theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(double pad MEMBER m_pad WRITE setPad NOTIFY fontChanged)
    Q_PROPERTY(double gutter MEMBER m_gutter WRITE setGutter NOTIFY fontChanged)   // left of the text besides the pad, where that is too small for the marks
    Q_PROPERTY(QSizeF cell READ cell NOTIFY fontChanged)                           // of one letter
    Q_PROPERTY(QSize grid READ grid NOTIFY gridChanged)

    // Pixels from the first row there is; `limit` is where the newest rows are seen. At the limit it stays there.
    Q_PROPERTY(double position READ position WRITE setPosition NOTIFY positionChanged)
    Q_PROPERTY(double limit READ limit NOTIFY positionChanged)

    // The cursor: where it has to be, and where it is drawn. `flown` says that it need not be there at once.
    Q_PROPERTY(QRectF goal READ goal NOTIFY goalChanged)
    Q_PROPERTY(QPointF cursorAt MEMBER m_at WRITE setCursorAt NOTIFY cursorAtChanged)
    Q_PROPERTY(QPointF cursorPull MEMBER m_pull WRITE setCursorPull NOTIFY cursorAtChanged) // direction × stretch
    Q_PROPERTY(bool blinking MEMBER m_mayBlink WRITE setBlinking NOTIFY themeChanged)
    Q_PROPERTY(int shape MEMBER m_shape WRITE setShape NOTIFY themeChanged)        // 1 block, 2 underline, 3 bar

    Q_PROPERTY(QVariantList marks READ marks NOTIFY marksChanged)                  // the commands whose prompts are seen
    Q_PROPERTY(QVariantList pictures READ pictures NOTIFY picturesChanged)         // { row, rows, words, began }
    Q_PROPERTY(QString selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap found READ found NOTIFY foundChanged)                   // { count, at, busy, wrong }
    Q_PROPERTY(bool full READ full NOTIFY fullChanged)                             // a program has the whole screen
    Q_PROPERTY(bool wheel MEMBER m_wheels NOTIFY fullChanged)                      // the program wants the wheel

  public:
    explicit Term(QQuickItem* parent = nullptr);
    ~Term() override;

    Session*     session() const { return m_session; }
    void         setSession(Session* s);
    void         setFamily(const QString& f);
    void         setSize(double s);
    void         setSpacing(double s);
    void         setPad(double p);
    void         setGutter(double g);
    QVariantMap  theme() const { return m_themeMap; }
    void         setTheme(const QVariantMap& t);
    QSizeF       cell() const { return m_glyphs ? QSizeF(m_glyphs->cell()) / m_dpr : QSizeF(8, 16); }
    QSize        grid() const { return m_grid; }
    double       position() const { return m_position; }
    double       limit() const { return m_limit; }
    void         setPosition(double p);
    QRectF       goal() const { return m_goal; }
    void         setCursorAt(QPointF p);
    void         setCursorPull(QPointF p);
    void         setBlinking(bool on);
    void         setShape(int s);
    QVariantList marks() const { return m_marks; }
    QVariantList pictures() const { return m_pictures; }
    QString      selected() const;
    QVariantMap  found() const;
    bool         full() const { return m_session && m_session->screen().alternate(); }

    Q_INVOKABLE void    selectAll();
    Q_INVOKABLE void    selectNothing();
    Q_INVOKABLE void    selectOutput(double line);               // of the command that begins in this line
    Q_INVOKABLE QString output(double line) const;
    Q_INVOKABLE void    copy(bool coloured);
    Q_INVOKABLE void    fold(double line);                       // the output of a command, or back again
    Q_INVOKABLE void    look(const QString& what, bool pattern, bool exactCase); // for this; nothing ends it
    Q_INVOKABLE double  step(int way);                           // to the next hit; gives the position to see it, or -1
    Q_INVOKABLE double  prompt(int way) const;                   // the position of the next prompt, or -1

  signals:
    void sessionChanged();
    void fontChanged();
    void themeChanged();
    void gridChanged();
    void positionChanged();
    void goalChanged(bool flown);
    void cursorAtChanged();
    void marksChanged();
    void picturesChanged();
    void selectionChanged();
    void foundChanged();
    void fullChanged();
    void typed(const QByteArray& bytes);                         // by the user: for the other panes
    void opened(const QString& kind, const QString& text, int row, int col);
    void menuWanted(double x, double y, const QString& kind, const QString& text);
    void pasteWanted(const QString& text);                       // with the middle button

  protected:
    void     updatePolish() override;
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;
    void     geometryChange(const QRectF& now, const QRectF& old) override;
    void     itemChange(ItemChange change, const ItemChangeData& data) override;
    void     timerEvent(QTimerEvent* e) override;
    void     keyPressEvent(QKeyEvent* e) override;
    void     keyReleaseEvent(QKeyEvent* e) override;
    void     focusInEvent(QFocusEvent* e) override;
    void     focusOutEvent(QFocusEvent* e) override;
    void     inputMethodEvent(QInputMethodEvent* e) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
    void     mousePressEvent(QMouseEvent* e) override;
    void     mouseMoveEvent(QMouseEvent* e) override;
    void     mouseReleaseEvent(QMouseEvent* e) override;
    void     mouseDoubleClickEvent(QMouseEvent* e) override;
    void     hoverMoveEvent(QHoverEvent* e) override;
    void     hoverLeaveEvent(QHoverEvent* e) override;
    void     wheelEvent(QWheelEvent* e) override;

  private:
    enum Grain { Letters, Words, Lines, Block };
    struct Spot { qint64 row; int col; bool right; };             // right: in the right half of the letter

    void   fit();                                                // the font to the screen, and the text to the place there is
    void   redo();                                               // everything, in the next frame
    void   heard();
    bool   settle(const Paper& paper);                           // position and limit; true: other rows are seen now
    void   compose(const Paper& paper, bool all);
    void   placeCursor(const Paper& paper);
    void   placeMarks(const Paper& paper);
    void   placePictures(const Paper& paper);
    void   blink(bool again);
    void   say(const QByteArray& bytes);                         // the user has typed
    const Command* commandAt(double line) const;
    bool   programHasMouse(Qt::KeyboardModifiers with) const;
    Spot   spotAt(QPointF p) const;
    void   mouseTo(QPointF p, Qt::KeyboardModifiers with);       // for the program
    void   select(Spot to);
    void   point(QPointF p, Qt::KeyboardModifiers with);
    std::pair<Pick, Range> pickAt(QPointF p) const;
    void   setSelection(const Range& r);
    double showing(const Paper& paper, qint64 row) const;        // the position that has it in the upper third

    QPointer<Session>       m_session;
    std::shared_ptr<Glyphs> m_glyphs;
    Sheet                   m_sheet;
    Page                    m_page;
    Finder                  m_finder;
    QVariantMap             m_themeMap;
    QVariantList            m_marks, m_pictures;
    std::vector<std::pair<qint64, qint64>> m_covered;            // lines under a picture
    QString                 m_family, m_preedit, m_wrong;
    double                  m_size = 13, m_spacing = 1.15, m_pad = 8, m_gutter = 0, m_dpr = 1, m_position = 0, m_limit = 0;
    QSize                   m_grid{0, 0};
    QRectF                  m_goal;
    QPointF                 m_at, m_pull, m_hover{-1, -1};
    int                     m_shape = 1, m_round = 0;
    qint64                  m_first = -1;                        // row that the sheet begins with
    Place                   m_anchor;                            // of the first row that is seen, while that is not the end
    double                  m_part = 0;                          // of it that is above the edge
    bool                    m_follows = true, m_all = true, m_unfit = true, m_mayBlink = true, m_dark = false, m_flicker = false, m_wasFull = false, m_scrolled = false, m_wheels = false;
    QBasicTimer             m_blink, m_wait, m_seek, m_pulling;
    int                     m_blinks = 0;                        // since something happened
    QElapsedTimer           m_typed, m_said;                     // when the last key and the last output came
    int                     m_busy = 0;                          // pieces of output one after another
    Grain                   m_grain = Letters;
    Range                   m_pivot;                             // what was taken first
    int                     m_pivotCol = 0;
    bool                    m_selecting = false, m_opening = false;
    QPointF                 m_pressed;
    QElapsedTimer           m_doubled;                           // for the third click
    int                     m_buttons = 0;                       // that the program knows of
    double                  m_wheel = 0;                         // of a line, not yet scrolled
};
