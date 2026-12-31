// What a Term does with the keyboard and the pointer.
#include "Keys.hpp"
#include "Paper.hpp"
#include "Term.hpp"

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStyleHints>
#include <cmath>

// ---- keyboard ------------------------------------------------------------------------------------------------
void Term::say(const QByteArray& bytes) {
    m_typed.restart();
    selectNothing();
    m_follows = true;
    blink(true);
    polish();
    m_session->write(bytes);
    emit typed(bytes);
}

static bool isCommand(int key) {
#ifdef Q_OS_MACOS
    return key == Qt::Key_Control;
#else
    return key == Qt::Key_Meta || key == Qt::Key_Super_L || key == Qt::Key_Super_R;
#endif
}

void Term::keyPressEvent(QKeyEvent* e) {
    const Held with = held(e->modifiers());
    if (isCommand(e->key()))
        point(m_hover, e->modifiers() | (isCommand(Qt::Key_Control) ? Qt::ControlModifier : Qt::MetaModifier));
    const bool walk = with.shift && !full() && (e->key() == Qt::Key_PageUp || e->key() == Qt::Key_PageDown || e->key() == Qt::Key_Home || e->key() == Qt::Key_End);
    const QByteArray bytes = !m_session || walk ? QByteArray() : bytesOf(e->key(), with, e->text(), e->modifiers() & Qt::KeypadModifier, m_session->screen().modes());
    e->setAccepted(!bytes.isEmpty());              // the rest is for the window
    if (!bytes.isEmpty())
        say(bytes);
}

void Term::keyReleaseEvent(QKeyEvent* e) {
    if (isCommand(e->key()))
        point(m_hover, Qt::NoModifier);
    e->ignore();
}

void Term::focusInEvent(QFocusEvent* e) {
    QQuickItem::focusInEvent(e);
    if (m_session)
        m_session->screen().focus(true);
    blink(true);
    polish();
}

void Term::focusOutEvent(QFocusEvent* e) {
    QQuickItem::focusOutEvent(e);
    if (m_session)
        m_session->screen().focus(false);
    blink(true);
    polish();
}

void Term::inputMethodEvent(QInputMethodEvent* e) {
    if (e->preeditString() != m_preedit) {
        m_preedit = e->preeditString();
        redo();
    }
    QString text = e->commitString();
    text.removeIf([](QChar c) { return c.category() == QChar::Other_Control; });
    if (!text.isEmpty() && m_session)
        say(text.toUtf8());
    e->accept();
}

QVariant Term::inputMethodQuery(Qt::InputMethodQuery query) const {
    switch (query) {
    case Qt::ImEnabled: return true;
    case Qt::ImCursorRectangle: return m_goal;
    case Qt::ImHints: return int(Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase | Qt::ImhSensitiveData); // a password may be typed here
    default: return QQuickItem::inputMethodQuery(query);
    }
}

// ---- pointer -------------------------------------------------------------------------------------------------
static VTermModifier modifier(Qt::KeyboardModifiers with) {
    const Held h = held(with);
    return VTermModifier((h.shift ? VTERM_MOD_SHIFT : 0) | (h.option ? VTERM_MOD_ALT : 0) | (h.control ? VTERM_MOD_CTRL : 0));
}

// Shift gives the pointer back to the user while a program has it.
bool Term::programHasMouse(Qt::KeyboardModifiers with) const {
    return m_session && m_session->running() && m_session->screen().modes().mouse != VTERM_PROP_MOUSE_NONE && !(with & Qt::ShiftModifier) && !held(with).command;
}

Term::Spot Term::spotAt(QPointF p) const {
    const QSizeF one = cell();
    const double x   = std::clamp((p.x() - m_pad - m_gutter) / one.width(), 0.0, double(std::max(1, m_grid.width())) - 0.001); // no page yet: it is made under the pointer
    return {qint64(std::max(0.0, std::floor((p.y() - m_pad + m_position) / one.height()))), int(x), x - std::floor(x) > 0.5};
}

void Term::mouseTo(QPointF p, Qt::KeyboardModifiers with) {
    const Spot spot = spotAt(p);
    const auto top  = Paper(m_session->screen()).above(); // it counts from the top of its screen
    m_session->screen().mouseMove(int(spot.row - top), spot.col, modifier(with));
}

std::pair<Pick, Range> Term::pickAt(QPointF p) const {
    const Paper paper(m_session->screen());
    const Spot  spot = spotAt(p);
    if (spot.row >= paper.rows())
        return {};
    const Place place = paper.at(spot.row, spot.col);
    const Cells line  = paper.line(place.line);
    if (place.cell >= int(line.size()))
        return {};
    if (const uint32_t link = line[place.cell].style.link) { // of the program (OSC 8): as far as it goes
        int from = place.cell, to = place.cell + 1;
        while (from > 0 && line[from - 1].style.link == link) --from;
        while (to < int(line.size()) && line[to].style.link == link) ++to;
        return {{Pick::Link, from, to, m_session->screen().link(link)}, {{place.line, from}, {place.line, to}}};
    }
    const Reading reading = paper.reading(place.line);
    Pick          pick    = thingAt(reading.text, reading.letter(place.cell));
    if (pick.kind == Pick::File) {
        const QString folder = m_session->property("folder").toString();
        QString       path   = pick.text.startsWith("~/") ? QDir::homePath() + pick.text.mid(1) : QDir(folder).absoluteFilePath(pick.text);
        if (!m_session->property("host").toString().isEmpty() || !QFileInfo::exists(path))
            return {};
        pick.text = QDir::cleanPath(path);
    }
    if (pick.kind == Pick::Nothing)
        return {};
    return {pick, {{place.line, reading.cell[pick.from]}, {place.line, reading.cell[pick.to]}}};
}

static const char* nameOf(Pick::Kind kind) {
    static constexpr const char* names[] = {"", "word", "link", "file", "number"};
    return names[kind];
}

// With ⌘ a link shows itself.
void Term::point(QPointF p, Qt::KeyboardModifiers with) {
    Range range;
    m_hover = p;
    if (held(with).command && m_session && contains(p))
        if (const auto [pick, where] = pickAt(p); pick.kind == Pick::Link || pick.kind == Pick::File)
            range = where;
    if (range != m_page.pointed) {
        m_page.pointed = range;
        redo();
    }
    setCursor(range.there() ? Qt::PointingHandCursor : programHasMouse(with) ? Qt::ArrowCursor : Qt::IBeamCursor);
}

void Term::hoverMoveEvent(QHoverEvent* e) {
    point(e->position(), e->modifiers());
    if (programHasMouse(e->modifiers()))
        mouseTo(e->position(), e->modifiers());
}

void Term::hoverLeaveEvent(QHoverEvent*) { point({-1, -1}, Qt::NoModifier); }

void Term::mousePressEvent(QMouseEvent* e) {
    forceActiveFocus(Qt::MouseFocusReason);
    if (!m_session)
        return;
    const Held with = held(e->modifiers());
    m_pressed       = e->position();
    if (programHasMouse(e->modifiers())) {
        const int button = e->button() == Qt::LeftButton ? 1 : e->button() == Qt::MiddleButton ? 2 : 3;
        m_buttons |= 1 << button;
        mouseTo(m_pressed, e->modifiers());
        m_session->screen().mouseButton(button, true, modifier(e->modifiers()));
        return;
    }
    if (e->button() == Qt::MiddleButton) {
        if (QGuiApplication::clipboard()->supportsSelection())
            emit pasteWanted(QGuiApplication::clipboard()->text(QClipboard::Selection));
        return;
    }
    if (e->button() == Qt::RightButton) {
        const auto [pick, range] = pickAt(m_pressed);
        if (!m_page.selection.there() && pick.kind != Pick::Nothing)
            setSelection(range);
        emit menuWanted(m_pressed.x(), m_pressed.y(), nameOf(pick.kind), pick.text);
        return;
    }
    if (with.command) {
        m_opening = true;
        return;
    }
    const Paper paper(m_session->screen());
    const Spot  spot  = spotAt(m_pressed);
    m_selecting       = true;
    if (with.shift && m_page.selection.there()) {   // longer or shorter
        const Place at = paper.at(spot.row, spot.col);
        m_pivot        = at < m_page.selection.from ? Range{m_page.selection.to, m_page.selection.to} : Range{m_page.selection.from, m_page.selection.from};
        return select(spot);
    }
    const bool third = m_doubled.isValid() && m_doubled.elapsed() < QGuiApplication::styleHints()->mouseDoubleClickInterval() && m_grain == Words;
    m_doubled.invalidate();
    m_grain    = third ? Lines : with.option ? Block : Letters;
    m_pivotCol = spot.col + (m_grain == Letters ? spot.right : 0);
    const Place at = paper.at(spot.row, m_pivotCol);
    m_pivot    = {at, at};
    third ? select(spot) : selectNothing();
}

void Term::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || programHasMouse(e->modifiers()) || !m_session)
        return mousePressEvent(e);
    m_doubled.start();
    m_grain     = Words;
    m_selecting = true;
    m_pivot     = {};
    select(spotAt(e->position()));
    m_pivot = m_page.selection;
}

void Term::mouseMoveEvent(QMouseEvent* e) {
    m_hover = e->position();
    if (m_buttons)
        mouseTo(m_hover, e->modifiers());
    else if (m_selecting && (m_hover - m_pressed).manhattanLength() > 3) {
        select(spotAt(m_hover));
        const bool out = !full() && (m_hover.y() < 0 || m_hover.y() > height());
        out && !m_pulling.isActive() ? m_pulling.start(16, this) : out ? void() : m_pulling.stop();
    }
}

void Term::mouseReleaseEvent(QMouseEvent* e) {
    if (m_buttons) {
        const int button = e->button() == Qt::LeftButton ? 1 : e->button() == Qt::MiddleButton ? 2 : 3;
        m_buttons &= ~(1 << button);
        m_session->screen().mouseButton(button, false, modifier(e->modifiers()));
    }
    if (std::exchange(m_opening, false) && (e->position() - m_pressed).manhattanLength() < 6)
        if (const auto [pick, range] = pickAt(e->position()); pick.kind == Pick::Link || pick.kind == Pick::File)
            emit opened(nameOf(pick.kind), pick.text, pick.row, pick.col);
    m_pulling.stop();
    if (std::exchange(m_selecting, false) && m_page.selection.there() && QGuiApplication::clipboard()->supportsSelection())
        QGuiApplication::clipboard()->setText(selected(), QClipboard::Selection);
}

void Term::wheelEvent(QWheelEvent* e) {
    const bool mouse = programHasMouse(e->modifiers());
    e->setAccepted(mouse || full());
    if (!e->isAccepted())
        return;                                    // the window scrolls, with weight
    m_wheel += e->pixelDelta().isNull() ? e->angleDelta().y() / 40.0 : e->pixelDelta().y() / cell().height();
    const int lines = int(m_wheel);
    m_wheel -= lines;
    for (int i = 0; i < std::min(std::abs(lines), 20); ++i) {
        if (mouse) {
            mouseTo(e->position(), e->modifiers());
            m_session->screen().mouseButton(lines > 0 ? 4 : 5, true, modifier(e->modifiers()));
        } else                                     // a program that knows no pointer, such as less: the arrows
            m_session->write(bytesOf(lines > 0 ? Qt::Key_Up : Qt::Key_Down, {}, {}, false, m_session->screen().modes()));
    }
}

// ---- selection -----------------------------------------------------------------------------------------------
void Term::select(Spot to) {
    const Paper paper(m_session->screen());
    if (m_grain == Block) {
        const Place at   = paper.at(to.row, to.col);
        Range       r{std::min(m_pivot.from, at), std::max(m_pivot.from, at), true, std::min(m_pivotCol, to.col), std::max(m_pivotCol, to.col) + 1};
        return setSelection(r);
    }
    Range now;
    if (m_grain == Letters) {
        const Place at = paper.at(to.row, to.col + to.right);
        now            = {at, at};
    } else {
        const Place at = paper.at(to.row, to.col);
        if (m_grain == Lines)
            now = {{at.line, 0}, {at.line + 1, 0}};
        else {
            const Reading line = paper.reading(at.line);
            Pick          pick = thingAt(line.text, line.letter(at.cell));
            if (pick.kind == Pick::Nothing)
                pick = wordAt(line.text, line.letter(at.cell));
            now = {{at.line, line.cell[pick.from]}, {at.line, line.cell[pick.to]}};
        }
    }
    if (m_pivot.from.there())
        now = {std::min(now.from, m_pivot.from), std::max(now.to, m_pivot.to)};
    // Half a letter is no letter.
    const auto tail = [&](Place p) { const Cells c = paper.line(p.line); return p.cell < int(c.size()) && c[p.cell].rune == Rune::TAIL; };
    now.from.cell -= tail(now.from);
    now.to.cell += tail(now.to);
    setSelection(now);
}

void Term::setSelection(const Range& r) {
    if (r == m_page.selection)
        return;
    m_page.selection = r;
    redo();
    emit selectionChanged();
}

void Term::selectNothing() { setSelection({}); }

void Term::selectAll() {
    if (!m_session)
        return;
    const Paper paper(m_session->screen());
    setSelection({{paper.first(), 0}, {paper.end(), 0}});
}
