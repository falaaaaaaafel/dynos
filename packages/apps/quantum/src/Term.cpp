#include "Term.hpp"
#include "Paper.hpp"

#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <cmath>

static constexpr int BLINK = 530, REST = 20;       // milliseconds; after that many blinks without a word it stays lit
static constexpr int SYNC  = 150;                  // a program that says “wait” and forgets us waits no longer than this

Term::Term(QQuickItem* parent) : QQuickItem(parent) {
    setFlags(ItemHasContents | ItemAcceptsInputMethod | ItemIsFocusScope);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
    setAcceptHoverEvents(true);
    setCursor(Qt::IBeamCursor);
    m_typed.start();
    m_said.start();
    m_page.hits = &m_finder.hits();
}

Term::~Term() = default;

void Term::setSession(Session* s) {
    if (s == m_session)
        return;
    if (m_session)
        m_session->disconnect(this);
    m_session = s;
    if (s) {
        connect(s, &Session::output, this, &Term::heard);
        s->screen().setPalette(m_page.theme.palette);
        s->screen().focus(hasActiveFocus());
    }
    m_finder.stop();
    m_page.selection = {};
    m_follows = m_unfit = true;
    redo();
    emit sessionChanged();
}

// A setting that is as it was changes nothing.
#define SET(name, type, member, effect) \
    void Term::name(type to) {          \
        if (to == member) return;       \
        member = to;                    \
        effect;                         \
    }
SET(setFamily, const QString&, m_family, m_unfit = true; redo(); emit fontChanged())
SET(setSize, double, m_size, m_unfit = true; redo(); emit fontChanged())
SET(setSpacing, double, m_spacing, m_unfit = true; redo(); emit fontChanged())
SET(setPad, double, m_pad, m_unfit = true; redo(); emit fontChanged())
SET(setGutter, double, m_gutter, m_unfit = true; redo(); emit fontChanged())
SET(setBlinking, bool, m_mayBlink, blink(true); emit themeChanged())
SET(setShape, int, m_shape, polish(); emit themeChanged())
SET(setCursorAt, QPointF, m_at, polish(); emit cursorAtChanged())
SET(setCursorPull, QPointF, m_pull, polish(); emit cursorAtChanged())
#undef SET

void Term::setTheme(const QVariantMap& t) {
    m_themeMap   = t;
    m_page.theme = Theme(t);
    if (m_session)
        m_session->screen().setPalette(m_page.theme.palette);
    redo();
    emit themeChanged();
}

void Term::redo() {
    m_all = true;
    polish();
}

void Term::geometryChange(const QRectF& now, const QRectF& old) {
    QQuickItem::geometryChange(now, old);
    if (now.size() != old.size()) {
        m_unfit = true;
        polish();
    }
}

void Term::itemChange(ItemChange change, const ItemChangeData& data) {
    QQuickItem::itemChange(change, data);
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged || change == ItemVisibleHasChanged) {
        m_unfit = true;
        redo();
    }
}

// A program has written.
void Term::heard() {
    m_busy = m_said.restart() < 40 ? std::min(m_busy + 1, 10) : 0;
    if (m_finder.active() && !m_seek.isActive())
        m_seek.start(0, this);
    blink(true);
    if (isVisible())                               // a tab in the background: all of it is drawn when it comes back
        polish();
}

void Term::fit() {
    m_unfit      = false;
    m_dpr        = window()->effectiveDevicePixelRatio();
    const auto g = Glyphs::of(Glyphs::family(m_family), m_size * m_dpr, m_spacing);
    if (g != m_glyphs) {
        m_glyphs = g;
        m_all    = true;
        emit fontChanged();
    }
    const QSizeF c = cell();
    const QSize  grid(std::max(2, int((width() - 2 * m_pad - m_gutter) / c.width() + 0.001)), std::max(1, int((height() - 2 * m_pad) / c.height() + 0.001)));
    if (grid != m_grid) {
        m_grid     = grid;
        m_all      = true;
        m_scrolled = true;                         // the cursor goes along with the text
        emit gridChanged();
    }
    if (m_session)
        m_session->resize(m_grid.width(), m_grid.height(), m_grid.width() * m_glyphs->cell().width(), m_grid.height() * m_glyphs->cell().height());
}

void Term::setPosition(double p) {
    if (p == m_position)
        return;
    m_position = p;
    m_follows  = p >= m_limit - 0.5;
    if (!m_follows && m_session) {
        const double high = cell().height(), row = std::max(0.0, std::floor(p / high));
        m_anchor = Paper(m_session->screen()).at(qint64(row), 0);
        m_part   = p - row * high;
    }
    m_scrolled = true;
    polish();
    emit positionChanged();
}

// New rows push the old ones up, but what is read stays where it is.
bool Term::settle(const Paper& paper) {
    const double high = cell().height(), limit = full() ? 0 : std::max<double>(0, double(paper.rows() - m_grid.height()) * high);
    const double position = m_follows ? limit + std::max(0.0, m_position - m_limit) : double(paper.rowOf(m_anchor)) * high + m_part;
    if (limit != m_limit || position != m_position) {
        m_limit    = limit;
        m_position = position;
        emit positionChanged();
    }
    const int    tall  = m_glyphs->cell().height();
    const qint64 at    = std::llround(m_position * m_dpr), first = std::max<qint64>(0, at / tall);
    m_sheet.offset     = int(at - first * tall);
    m_sheet.height     = m_grid.height() * tall;
    return std::exchange(m_first, first) != first;
}

void Term::updatePolish() {
    if (!m_session || !window() || width() <= 0 || height() <= 0)
        return;
    if (m_unfit)
        fit();
    Screen& screen = m_session->screen();
    if (screen.modes().sync && !m_all) {           // it is in the middle of a picture: the old one stays
        if (!m_wait.isActive())
            m_wait.start(SYNC, this);
        return;
    }
    m_wait.stop();
    if (full() != m_wasFull) {
        m_wasFull = full();
        m_follows = m_all = true;
        m_position        = m_limit;
        m_page.selection  = {};
        emit fullChanged();
        emit selectionChanged();
    }
    if (const bool wheels = full() || programHasMouse({}); wheels != m_wheels) {
        m_wheels = wheels;
        emit fullChanged();
    }
    m_glyphs->makeRoom();
    if (std::exchange(m_round, m_glyphs->round()) != m_round || m_sheet.glyphs != m_glyphs || m_page.inverse != screen.inverse())
        m_all = true;
    m_sheet.glyphs = m_glyphs;
    m_page.inverse = screen.inverse();
    if (const QSize size(m_grid.width(), m_grid.height() + 1); size != m_sheet.size) {
        m_sheet.reset(size);
        m_all = true;
    }
    const Paper paper(screen);
    const bool  other = settle(paper);
    placePictures(paper);
    compose(paper, std::exchange(m_all, false) || other);
    placeCursor(paper);
    placeMarks(paper);
    update();
}

void Term::compose(const Paper& paper, bool all) {
    Screen&   screen = m_session->screen();
    const int cols   = m_sheet.size.width();
    int       next   = 0;
    if (all)
        m_flicker = false;
    const auto set = [&](int i, Place place, const Cell* cells, int count) {
        Ready* out = m_sheet.row(i);
        const bool covered = std::any_of(m_covered.begin(), m_covered.end(), [&](const auto& c) { return place.line >= c.first && place.line < c.second; });
        m_page.set(out, cols, place, cells, covered ? 0 : count, *m_glyphs);
        m_sheet.dirty[i] = 1;
        m_flicker = m_flicker || std::any_of(out, out + cols, [](const Ready& r) { return r.marks & Ready::Blink; });
    };
    paper.read(m_first, m_sheet.size.height(), [&](int i, Place place, const Cell* cells, int count) {
        const int  y       = paper.onScreen(m_first + i);
        const bool changed = y >= 0 && screen.takeChanged(y);
        next               = i + 1;
        if (y >= 0 && y == screen.cursor().row && !m_preedit.isEmpty()) { // a word that is still being chosen
            Cells mine(cells, cells + count);
            Paint style;
            style.setUnder(Paint::Single);
            for (int x = screen.cursor().col, k = 0; k < m_preedit.size() && x < cols; ++x, ++k)
                mine[x] = {m_preedit[k].unicode(), style};
            set(i, place, mine.data(), count);
        } else if (all || changed)
            set(i, place, cells, count);
    });
    for (; all && next < m_sheet.size.height(); ++next)
        set(next, {}, nullptr, 0);
}

void Term::placeCursor(const Paper& paper) {
    const Screen&  screen = m_session->screen();
    const VTermPos c      = screen.cursor();
    const QSizeF   one    = cell();
    const Row&     row    = screen.row(c.row);
    const int      wide   = c.col + 1 < int(row.cells.size()) && row.cells[c.col + 1].rune == Rune::TAIL ? 2 : 1;
    const QRectF   goal(m_pad + m_gutter + (c.col + m_preedit.size()) * one.width(), m_pad + double(paper.ofScreen(c.row)) * one.height() - m_position, wide * one.width(), one.height());
    const bool     shown  = screen.cursorShown() && !row.hidden && m_session->running();
    if (goal != m_goal) {
        const QPointF way   = goal.topLeft() - m_goal.topLeft();
        const bool    small = way.y() == 0 && std::abs(way.x()) <= 2.01 * one.width() && m_typed.elapsed() < 200;
        const bool    fly   = shown && !m_goal.isEmpty() && !small && !m_scrolled && m_busy < 3;
        m_goal              = goal;
        if (!fly) {
            m_at   = goal.topLeft();
            m_pull = {};
        }
        emit goalChanged(fly);
        updateInputMethod(Qt::ImCursorRectangle);
    }
    m_scrolled = false;

    const int     shape = screen.cursorShape() == Screen::Block ? m_shape : int(screen.cursorShape());
    const QPointF at((m_at.x() - m_pad - m_gutter) * m_dpr, (m_at.y() - m_pad) * m_dpr + m_sheet.offset);
    const QSizeF  size = goal.size() * m_dpr;
    const double  thin = std::max(1.0, std::round(1.5 * m_dpr));
    Sheet::Cursor& out = m_sheet.cursor;
    out.outline        = !hasActiveFocus();
    out.where          = !shown ? QRectF() : shape == Screen::Bar ? QRectF(at, QSizeF(thin, size.height())) : shape == Screen::Underline ? QRectF(at.x(), at.y() + size.height() - thin, size.width(), thin) : QRectF(at, size);
    const double pull  = std::hypot(m_pull.x(), m_pull.y());
    out.along          = pull > 0 ? m_pull / pull : QPointF(1, 0);
    out.stretch        = std::max(1.0, pull);
    out.corner         = std::min({out.where.width() / 2, out.where.height() / 2, 2.0 * m_dpr});
    out.body           = QColor::fromRgb(m_page.theme.palette.cursor);
    out.ink            = QColor::fromRgb(m_page.theme.palette.ground);
    if (m_dark && m_mayBlink && screen.cursorBlinks() && !out.outline)
        out.where = {};
    m_sheet.dark = m_dark;
}

// The commands whose prompts are seen. Their rows count from the top of all, so scrolling changes nothing here.
void Term::placeMarks(const Paper& paper) {
    QVariantList marks;
    const auto&  all = m_session->screen().commands();
    if (!full() && m_pad + m_gutter >= 16) { // as much room as a mark takes
        const Place from = paper.at(m_first, 0), to = paper.at(m_first + m_sheet.size.height(), 0);
        for (auto c = std::lower_bound(all.begin(), all.end(), from.line, [](const Command& c, qint64 line) { return c.prompt.line < line; }); c != all.end() && c->prompt.line <= to.line; ++c)
            marks << QVariantMap{{"row", paper.rowOf(c->prompt)}, {"line", c->prompt.line}, {"ran", c->ran()}, {"done", c->done()}, {"exit", c->exit}, {"text", c->text},
                                 {"seconds", double(c->ended - c->began) / 1000}, {"foldable", c->done() && c->end.line > c->output.line}, {"folded", c->done() && c->end.line > c->output.line && paper.hidden(c->output.line)}};
    }
    if (marks != m_marks) {
        m_marks = marks;
        emit marksChanged();
    }
}

// What they show stands in the letters under them too, which are not drawn while the picture is there.
void Term::placePictures(const Paper& paper) {
    QVariantList pictures;
    m_covered.clear();
    if (!full())
        for (const Picture& p : m_session->screen().pictures())
            if (p.needs <= m_session->screen().cols() && !paper.hidden(p.at.line)) {
                pictures << QVariantMap{{"row", paper.rowOf(p.at)}, {"rows", p.rows}, {"words", p.words}, {"began", double(p.began)}};
                m_covered.emplace_back(p.at.line, p.at.line + p.rows);
            }
    if (pictures == m_pictures)
        return;
    m_pictures = pictures;
    m_all      = true;
    emit picturesChanged();
}

QSGNode* Term::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
    auto* node = static_cast<SheetNode*>(old);
    const bool can = window()->rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL;
    if (!can || !m_sheet.glyphs || m_sheet.size.isEmpty()) {
        delete node;
        return nullptr;
    }
    if (!node)
        node = new SheetNode;
    node->take(window(), m_sheet, {m_pad + m_gutter, m_pad}, m_dpr);
    return node;
}

void Term::blink(bool again) {
    if (again) {
        m_blinks = 0;
        m_dark   = false;
    }
    const bool wanted = m_blinks < REST && isVisible() && (m_flicker || (hasActiveFocus() && m_mayBlink && m_session && m_session->screen().cursorBlinks()));
    if (!wanted) {
        m_blink.stop();
        m_dark = false;
    } else if (again || !m_blink.isActive())
        m_blink.start(BLINK, this);
}

void Term::timerEvent(QTimerEvent* e) {
    if (e->timerId() == m_blink.timerId()) {
        ++m_blinks;
        m_dark = !m_dark;
        blink(false);
        polish();
    } else if (e->timerId() == m_wait.timerId()) {
        m_wait.stop();
        redo();
    } else if (e->timerId() == m_seek.timerId()) {
        if (!m_session || !m_finder.step(m_session->screen(), 8))
            m_seek.stop();
        redo();
        emit foundChanged();
    } else if (e->timerId() == m_pulling.timerId()) { // the pointer is held past an edge: further is faster
        const double out = m_hover.y() < 0 ? m_hover.y() : std::max(0.0, m_hover.y() - height());
        setPosition(std::clamp(m_position + out * 0.25, 0.0, m_limit));
        select(spotAt(m_hover));
    }
}
