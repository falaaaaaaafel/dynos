// What programs say to the screen, as far as libvterm does not know it: colours and lines, modes, links, the folder,
// the marks of the shell.
#include "Screen.hpp"

#include <QDateTime>
#include <QUrl>
#include <algorithm>

static constexpr int       LONGEST = 1 << 20;   // bytes of a string; only the clipboard needs that many
static constexpr qsizetype LINKS   = 16 << 20;  // bytes of all links
static constexpr size_t    COMMANDS = 5000;
static constexpr size_t    PICTURES = 50;

// A title or a folder is text for people: nothing in it may do anything.
static QString plain(const QByteArray& bytes, int most) {
    QString text = QString::fromUtf8(bytes.left(most * 4)).left(most);
    text.removeIf([](QChar c) { return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format || c.category() == QChar::Separator_Line || c.category() == QChar::Separator_Paragraph; });
    return text;
}

// ---- how letters look -------------------------------------------------------------------------------
// 38;5;n  38;2;r;g;b  38:2:r:g:b  38:2:space:r:g:b. `i` stands on the 38 and is moved to the last number of it.
static uint32_t colour(const Sequence& s, int& i, uint32_t old) {
    const int from = i + 1;
    int       parts = 0;
    while (from + parts < s.count && s.under[from + parts])
        ++parts;
    const int kind = s.at(from, 0);
    if (kind == 5) {
        i = std::min(from + 1, s.count - 1);
        return Ink::named(s.at(from + 1, 0));
    }
    if (kind != 2) {
        i = parts ? i + parts : std::min(from, s.count - 1);
        return old;
    }
    const int rgb = from + 1 + (parts > 4);
    i             = parts ? i + parts : std::min(from + 3, s.count - 1);
    return Ink::rgb(s.at(rgb, 0), s.at(rgb + 1, 0), s.at(rgb + 2, 0));
}

void Screen::look(const Sequence& s) {
    for (int i = 0; i < s.count; ++i) {
        const int n = s.at(i, 0);
        switch (n) {
        case 0: { const uint32_t link = m_pen.link; m_pen = {}; m_pen.link = link; break; }
        case 1: m_pen.set(Paint::Bold, true); break;
        case 2: m_pen.set(Paint::Dim, true); break;
        case 3: m_pen.set(Paint::Italic, true); break;
        case 4:
            if (i + 1 < s.count && s.under[i + 1])
                m_pen.setUnder(std::min(s.at(++i, 1), int(Paint::Dashed)));
            else
                m_pen.setUnder(Paint::Single);
            break;
        case 5: case 6: m_pen.set(Paint::Blink, true); break;
        case 7: m_pen.set(Paint::Inverse, true); break;
        case 8: m_pen.set(Paint::Hidden, true); break;
        case 9: m_pen.set(Paint::Strike, true); break;
        case 21: m_pen.setUnder(Paint::Double); break;
        case 22: m_pen.set(Paint::Bold | Paint::Dim, false); break;
        case 23: m_pen.set(Paint::Italic, false); break;
        case 24: m_pen.setUnder(Paint::None); break;
        case 25: m_pen.set(Paint::Blink, false); break;
        case 27: m_pen.set(Paint::Inverse, false); break;
        case 28: m_pen.set(Paint::Hidden, false); break;
        case 29: m_pen.set(Paint::Strike, false); break;
        case 38: m_pen.fg = colour(s, i, m_pen.fg); break;
        case 39: m_pen.fg = 0; break;
        case 48: m_pen.bg = colour(s, i, m_pen.bg); break;
        case 49: m_pen.bg = 0; break;
        case 53: m_pen.set(Paint::Overline, true); break;
        case 55: m_pen.set(Paint::Overline, false); break;
        case 58: m_pen.line = colour(s, i, m_pen.line); break;
        case 59: m_pen.line = 0; break;
        default:
            if (n >= 30 && n < 38) m_pen.fg = Ink::named(n - 30);
            else if (n >= 40 && n < 48) m_pen.bg = Ink::named(n - 40);
            else if (n >= 90 && n < 98) m_pen.fg = Ink::named(n - 82);
            else if (n >= 100 && n < 108) m_pen.bg = Ink::named(n - 92);
        }
    }
}

// ---- modes ---------------------------------------------------------------------------------------------
bool Screen::mode(const Sequence& s, bool on) {
    bool ours = true;            // nothing in it that libvterm knows
    for (int i = 0; i < s.count; ++i) {
        const int n = s.at(i, 0);
        if (n == 2026) m_modes.sync = on;
        else if (n == 2031) m_modes.colours = on;
        else ours = false;
        if (n == 1) m_modes.cursorKeys = on;
        if (n == 2004) m_modes.bracketed = on;
        if (n == 1048 || n == 1049) (on ? m_savedPen : m_pen) = on ? m_pen : m_savedPen;
    }
    if (!on && s.count == 1 && s.at(0, 0) == 1049 && m_alternate && m_moved) {
        const VTermPos at = m_mainCursor; // libvterm would put the cursor where it was in the old size
        say("\x1b[?1049l");
        say(("\x1b[" + std::to_string(at.row + 1) + ";" + std::to_string(at.col + 1) + "H").c_str());
        return true;
    }
    return ours;
}

bool Screen::sequence(const Sequence& s) {
    if (s == "m") return look(s), true;
    if (s == "?h" || s == "?l") return mode(s, s.final == 'h');
    if (s == "?$p" && (s.at(0, 0) == 2026 || s.at(0, 0) == 2031)) {
        const bool on = s.at(0, 0) == 2026 ? m_modes.sync : m_modes.colours;
        m_ears.answer("\x1b[?" + QByteArray::number(s.at(0, 0)) + (on ? ";1$y" : ";2$y"));
        return true;
    }
    if (s == "?n" && s.at(0, 0) == 996) return tellColours(), true;
    if (s == ">m") {
        if (s.at(0, 4) == 4)
            m_modes.otherKeys = std::min(s.at(1, 0), 2);
        return true;
    }
    if (s == "?m" && s.at(0, 0) == 4) return m_ears.answer("\x1b[>4;" + QByteArray::number(m_modes.otherKeys) + "m"), true;
    if (s == "r") m_top = std::max(0, s.at(0, 1) - 1);
    if (s == "!p") reset();
    if (s == "b") {              // the last letter again; libvterm does not come back when there was none
        const QByteArray letter = Rune::text(m_last).toUtf8();
        for (int n = std::min(std::max(s.at(0, 1), 1), m_cols * m_rows); n && !letter.isEmpty(); --n)
            pass(letter.data(), size_t(letter.size()));
        return true;
    }
    return false;
}

void Screen::reset() {
    if (m_alternate)             // libvterm would forget to leave it
        say("\x1b[?1047l");
    m_modes = {};
    m_top   = 0;
}

bool Screen::escape(char what) {
    switch (what) {
    case '7': m_savedPen = m_pen; break;
    case '8':                    // libvterm does not look whether the saved place still exists, but here it does
        m_pen = m_savedPen;
        say("\x1b[?1048l");
        return true;
    case '=': m_modes.keypad = true; break;
    case '>': m_modes.keypad = false; break;
    case 'c':
        reset();
        m_last = Rune::EMPTY;
    }
    return false;
}

bool Screen::property(VTermProp prop, const VTermValue& value) {
    switch (prop) {
    case VTERM_PROP_CURSORVISIBLE: m_shown = value.boolean; break;
    case VTERM_PROP_CURSORBLINK: m_blinks = value.boolean; break;
    case VTERM_PROP_CURSORSHAPE: m_shape = Shape(value.number); break;
    case VTERM_PROP_MOUSE: m_modes.mouse = value.number; break;
    case VTERM_PROP_REVERSE:
        m_inverse = value.boolean;
        touch(0, m_rows);
        break;
    case VTERM_PROP_TITLE: hear(2, value.string); break;
    case VTERM_PROP_ALTSCREEN:
        if (value.boolean && !m_alternate) {
            m_mainCursor = m_cursor;
            m_moved      = false;
        }
        m_alternate = value.boolean;
        touch(0, m_rows);
        break;
    default: break;
    }
    return true;
}

// ---- strings (OSC) ---------------------------------------------------------------------------------------
void Screen::hear(int command, VTermStringFragment part) {
    if (part.initial)
        m_heard.clear();
    if (part.len && m_heard.size() + qsizetype(part.len) <= LONGEST)
        m_heard.append(part.str, qsizetype(part.len));
    if (!part.final)
        return;
    const QByteArray text = std::exchange(m_heard, {});
    const auto       reply = [&](const QByteArray& what, QRgb c) {
        const auto two = [](int v) { return QByteArray::number(v * 257, 16).rightJustified(4, '0'); };
        m_ears.answer("\x1b]" + what + ";rgb:" + two(qRed(c)) + "/" + two(qGreen(c)) + "/" + two(qBlue(c)) + "\x1b\\");
    };
    switch (command) {
    case 2: m_ears.titled(plain(text, 200)); break;
    case 4:
        if (const auto parts = text.split(';'); parts.size() == 2 && parts[1] == "?")
            reply("4;" + QByteArray::number(parts[0].toInt() & 255), m_palette.named[parts[0].toInt() & 255]);
        break;
    case 7: {
        const QUrl url(QString::fromUtf8(text));
        if (url.scheme() == "file" && url.path().startsWith('/'))
            m_ears.went(plain(url.host().toUtf8(), 200), plain(url.path(QUrl::FullyDecoded).toUtf8(), 4096));
        break;
    }
    case 8: {                    // 8;parameters;link
        const QString link = plain(text.mid(text.indexOf(';') + 1), 2048);
        m_pen.link         = 0;
        // One click opens it, so a program may only name what cannot start another program.
        static const QStringList MAY{"http", "https", "mailto", "ftp", "file"};
        if (!MAY.contains(QUrl(link).scheme()))
            break;
        if (const auto it = m_linkIds.constFind(link); it != m_linkIds.cend())
            m_pen.link = *it;
        else if (m_linkBytes < LINKS) {
            m_linkBytes += link.size() * 2;
            m_links.push_back(link);
            m_pen.link = m_linkIds[link] = uint32_t(m_links.size());
        }
        break;
    }
    case 9:
        if (!text.startsWith("4;"))
            m_ears.announced({}, plain(text, 400));
        break;
    case 10: if (text == "?") reply("10", m_palette.text); break;
    case 11: if (text == "?") reply("11", m_palette.ground); break;
    case 12: if (text == "?") reply("12", m_palette.cursor); break;
    case 52: if (!text.isEmpty()) m_ears.copied(text); break;
    case 133: mark(text); break;
    case 777:
        if (const auto parts = text.split(';'); parts.size() >= 3 && parts[0] == "notify")
            m_ears.announced(plain(parts[1], 100), plain(parts.mid(2).join(';'), 400));
        break;
    case 7717: picture(text); break;
    }
}

void Screen::picture(const QByteArray& what) {            // portrait;rows;needs;words…
    const auto parts = what.split(';');
    if (m_alternate || parts.size() < 7 || parts.size() > 40 || parts.size() % 2 == 0 || parts[0] != "portrait")
        return;
    Picture p{.at = place(m_cursor.row, 0), .rows = parts[1].toInt(), .needs = parts[2].toInt(), .words = {}, .began = QDateTime::currentMSecsSinceEpoch()};
    if (p.rows < 3 || p.rows > 60 || p.needs < 1)
        return;
    for (const QByteArray& word : parts.mid(3))
        p.words << plain(QByteArray::fromPercentEncoding(word), 100);
    std::erase_if(m_pictures, [&](const Picture& old) { return old.at.line == p.at.line; });
    if (m_pictures.size() == PICTURES)
        m_pictures.erase(m_pictures.begin());
    m_pictures.push_back(std::move(p));
}

void Screen::mark(const QByteArray& what) {
    if (m_alternate || what.isEmpty())
        return;
    const Place here = place(m_cursor.row, m_cursor.col);
    const auto  last = m_commands.empty() ? nullptr : &m_commands.back();
    const auto  open = last && last->ran() && !last->done() ? last : nullptr;
    switch (what[0]) {
    case 'A':
        if (m_cursor.col == 0)   // a prompt never goes on with what is above it
            m_main[m_cursor.row].wrapped = false;
        if (last && !last->ran())
            m_commands.pop_back();
        if (m_commands.size() == COMMANDS)
            m_commands.erase(m_commands.begin(), m_commands.begin() + COMMANDS / 10);
        m_commands.push_back({.prompt = place(m_cursor.row, m_cursor.col)});
        break;
    case 'B':
        if (last && !last->ran())
            last->typed = here;
        break;
    case 'C':
        if (last && !last->ran()) {
            last->output = here;
            last->began  = QDateTime::currentMSecsSinceEpoch();
            if (const qsizetype at = what.indexOf("cmdline_url="); at >= 0)
                last->text = QUrl::fromPercentEncoding(what.mid(at + 12)).left(4096).trimmed();
            last->text.removeIf([](QChar c) { return c.category() == QChar::Other_Control && c != '\n' && c != '\t'; });
            m_ears.began(*last);
        }
        break;
    case 'D':
        if (open) {
            open->end   = here;
            open->ended = QDateTime::currentMSecsSinceEpoch();
            open->exit  = what.startsWith("D;") ? what.mid(2).split(';')[0].toInt() : -1;
            m_ears.ended(*open);
        }
        break;
    }
}

// ---- places and folds ------------------------------------------------------------------------------------
// The line that a row belongs to and how far into it. A row past the end gives the place after everything.
std::vector<Place> Screen::places() const {
    std::vector<Place> out(m_rows + 1);
    if (m_alternate) {
        for (int y = 0; y <= m_rows; ++y)
            out[y] = {y, 0};
        return out;
    }
    const bool any  = m_history.end() > m_history.first();
    Place      next = {m_history.end() - 1, any ? m_history.cells(m_history.end() - 1) : 0};
    for (int y = 0; y < m_rows; ++y) {
        if (!m_main[y].wrapped || (!y && !any))
            next = {next.line + 1, 0};
        out[y] = next;
        next.cell += m_main[y].length(true);
    }
    out[m_rows] = {next.line + 1, 0};
    return out;
}

Place Screen::place(int row, int col) const {
    Place at = places()[std::clamp(row, 0, m_rows)];
    at.cell += col;
    return at;
}

void Screen::fold(qint64 from, qint64 to, bool on) {
    for (qint64 line = std::max(from, m_history.first()); line < std::min(to, m_history.end()); ++line)
        m_history.hide(line, on);
    const auto all = places();
    for (int y = 0; y < m_rows; ++y)
        if (all[y].line >= from && all[y].line < to)
            m_main[y].hidden = on;
    touch(0, m_rows);
    ++m_version;
}

// ---- to the program -----------------------------------------------------------------------------------------
void Screen::setPalette(const Palette& p) {
    const bool dark = qGray(m_palette.ground) < 128;
    m_palette       = p;
    if (m_modes.colours && dark != (qGray(p.ground) < 128))
        tellColours();
}

void Screen::tellColours() { m_ears.answer(qGray(m_palette.ground) < 128 ? "\x1b[?997;1n" : "\x1b[?997;2n"); }

QByteArray Screen::paste(const QString& text) const {
    QString clean = text;
    clean.replace("\r\n", "\r").replace('\n', '\r');
    // Without the control characters there is no way out of the brackets.
    clean.removeIf([](QChar c) { return c.category() == QChar::Other_Control && c != '\r' && c != '\t'; });
    return m_modes.bracketed ? "\x1b[200~" + clean.toUtf8() + "\x1b[201~" : clean.toUtf8();
}

void Screen::mouseMove(int row, int col, VTermModifier with) { vterm_mouse_move(m_vt, std::clamp(row, 0, m_rows - 1), std::clamp(col, 0, m_cols - 1), with); }
void Screen::mouseButton(int button, bool pressed, VTermModifier with) { vterm_mouse_button(m_vt, button, pressed, with); }
void Screen::focus(bool in) { in ? vterm_state_focus_in(m_state) : vterm_state_focus_out(m_state); }
