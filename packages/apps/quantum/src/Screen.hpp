// The screen of a terminal: libvterm understands what a program writes, this keeps the letters, what has scrolled away,
// and where each command begins and ends. It knows nothing of windows, processes or fonts.
#pragma once
#include "History.hpp"
#include "Sieve.hpp"
#include <QByteArray>
#include <QHash>
#include <QRgb>
#include <array>
#include <vterm.h>

struct Row {
    Cells cells;
    int   used    = 0;           // from here on nothing was ever written: a wide window costs no more than a narrow one
    bool  wrapped = false;       // it goes on with the line above
    bool  hidden  = false;       // folded away
    void  fill(int from, int to, const Cell& with);
    // Where its letters end. Spaces count when the line goes on below, or two words would become one.
    int   length(bool goesOn) const;
};

struct Palette {
    QRgb                  text = 0xffffffff, ground = 0xff000000, cursor = 0xffffffff;
    std::array<QRgb, 256> named{};
};

// One command with its prompt, as the shell marks them (OSC 133).
struct Command {
    Place   prompt, typed, output, end;
    int     exit  = -1;          // -1: not known
    qint64  began = 0, ended = 0; // milliseconds since 1970
    QString text;
    bool    ran() const { return output.there(); }
    bool    done() const { return end.there(); }
};

// The logo and a few words, drawn finer than letters can be, over rows that say the same (OSC 7717, qml/Portrait.qml).
// It is there while its lines, which are `needs` letters long, do not have to break.
struct Picture {
    Place       at;
    int         rows = 0, needs = 0;
    QStringList words;           // a title and what follows it, then names and values in turn
    qint64      began = 0;       // milliseconds since 1970
};

// What the screen tells the one that owns it.
class ScreenEars {
  public:
    virtual ~ScreenEars() = default;
    virtual void answer(const QByteArray& bytes) = 0;       // for the program
    virtual void titled(const QString& title) = 0;
    virtual void went(const QString& host, const QString& folder) = 0;
    virtual void rang() = 0;
    virtual void copied(const QByteArray& text) = 0;        // the program wants this in the clipboard
    virtual void announced(const QString& title, const QString& body) = 0;
    virtual void began(Command& command) = 0;               // may fill in the text
    virtual void ended(const Command& command) = 0;
};

class Screen : private Sieve {
  public:
    enum Shape { Block = 1, Underline, Bar };
    struct Modes {               // what the program has asked for
        bool cursorKeys = false, keypad = false, bracketed = false, sync = false, colours = false;
        int  otherKeys  = 0;     // modifyOtherKeys of xterm
        int  mouse      = VTERM_PROP_MOUSE_NONE;
    };

    Screen(ScreenEars& ears, int cols, int rows, int history = 100000);
    ~Screen() override;

    using Sieve::feed;
    void resize(int cols, int rows);
    void clear();                // the lines above, and all but the line of the cursor
    void setPalette(const Palette& p);

    int            cols() const { return m_cols; }
    int            rows() const { return m_rows; }
    const Row&     row(int r) const { return grid()[r]; }
    const History& history() const { return m_history; }
    bool           alternate() const { return m_alternate; }
    VTermPos       cursor() const { return m_cursor; }
    bool           cursorShown() const { return m_shown; }
    bool           cursorBlinks() const { return m_blinks; }
    Shape          cursorShape() const { return m_shape; }
    bool           inverse() const { return m_inverse; }
    const Modes&   modes() const { return m_modes; }
    QString        link(uint32_t id) const { return id && id <= m_links.size() ? m_links[id - 1] : QString(); }
    quint64        version() const { return m_version; } // goes up with every change
    bool           takeChanged(int r);                   // since the last time it was asked

    Place              place(int row, int col) const;
    std::vector<Place> places() const;                     // where each row begins, and the end of all
    const std::vector<Command>& commands() const { return m_commands; }
    const std::vector<Picture>& pictures() const { return m_pictures; }
    void           fold(qint64 from, qint64 to, bool on); // lines, without the last one

    QByteArray     paste(const QString& text) const;     // as the program wants to get it, and nothing in it that is a command
    void           mouseMove(int row, int col, VTermModifier with);
    void           mouseButton(int button, bool pressed, VTermModifier with);
    void           focus(bool in);

  private:
    friend struct Vterm;         // the callbacks
    using Grid = std::vector<Row>;
    Grid&       grid() { return m_alternate ? m_other : m_main; }
    const Grid& grid() const { return m_alternate ? m_other : m_main; }

    void pass(const char* data, size_t size) override;
    bool sequence(const Sequence& s) override;
    bool escape(char what) override;
    void say(const char* text) { pass(text, strlen(text)); }
    void look(const Sequence& s);                         // SGR
    bool mode(const Sequence& s, bool on);

    void put(const VTermGlyphInfo& glyph, VTermPos at);
    void erase(VTermRect rect, bool selective);
    bool scroll(VTermRect rect, int down, int right);    // false: libvterm shall do it with move() and erase()
    void move(VTermRect to, VTermRect from);
    bool property(VTermProp prop, const VTermValue& value);
    void reflow(int cols, int rows, VTermStateFields& fields);
    void rewrap(int cols, int rows, VTermPos& cursor);
    void hear(int command, VTermStringFragment part);     // OSC
    void reset();
    void tellColours();
    void mark(const QByteArray& what);                    // OSC 133
    void picture(const QByteArray& what);                 // OSC 7717
    void touch(int from, int to);
    void keep(const Row& row, bool goesOn);
    void drop();                                          // what has scrolled away
    Cell blank() const { return {Rune::EMPTY, {.bg = m_pen.bg}}; }

    ScreenEars&          m_ears;
    VTerm*               m_vt;
    VTermState*          m_state;
    int                  m_cols, m_rows;
    Grid                 m_main, m_other;
    std::vector<char>    m_changed;
    History              m_history;
    std::vector<Command> m_commands;
    std::vector<Picture> m_pictures;
    std::vector<QString> m_links;
    QHash<QString, uint32_t> m_linkIds;
    qsizetype            m_linkBytes = 0;
    Palette              m_palette;
    Paint                m_pen, m_savedPen;
    Modes                m_modes;
    VTermPos             m_cursor{0, 0}, m_mainCursor{0, 0};
    Shape                m_shape = Block;
    bool                 m_shown = true, m_blinks = true, m_inverse = false, m_alternate = false;
    bool                 m_moved = false;                 // the main screen got another size while it was away
    int                  m_top   = 0;                     // of the part that scrolls
    char32_t             m_last  = Rune::EMPTY;           // letter, for REP
    quint64              m_version = 0;
    QByteArray           m_heard;                         // of a string that is not whole yet
    char                 m_buffer[4096];
};
