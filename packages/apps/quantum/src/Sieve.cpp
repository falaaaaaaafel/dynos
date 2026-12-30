#include "Sieve.hpp"

#include <QChar>
#include <algorithm>
#include <utility>

static constexpr size_t LONGEST = 256; // bytes of a sequence; a sane one has less than 100
static constexpr int    ROOM    = 16;  // numbers that libvterm has memory for
static constexpr int    MARKS   = 8;   // on one letter; libvterm shows five

static bool control(char c) { return static_cast<unsigned char>(c) < 0x20 && c != 0x1b && c != 0x18 && c != 0x1a; }
static bool last(char c) { return c >= 0x40 && c < 0x7f; }

bool Sequence::operator==(const char* form) const {
    const char own[] = {leader, middle, final};
    for (const char c : own)
        if (c && *form++ != c)
            return false;
    return !*form;
}

// The numbers of a sequence. False if no sane program would write it.
static bool read(const std::string& text, Sequence& s) {
    const size_t end = text.size() - 1;
    size_t       i   = 2;
    s.final          = text[end];
    if (!last(s.final))
        return false;
    if (text[i] >= '<' && text[i] <= '?')
        s.leader = text[i++];
    int  value = -1;
    bool under = false;
    for (; i <= end; ++i) {
        const char c = text[i];
        if (c >= '0' && c <= '9') {
            value = std::max(value, 0) * 10 + c - '0';
            if (value > 99999)
                return false;
            continue;
        }
        const bool middle = c >= ' ' && c <= '/';
        if ((c != ';' && c != ':' && !middle && i != end) || s.count == Sequence::MOST)
            return false;
        s.number[s.count]  = value;
        s.under[s.count++] = under;
        under              = c == ':';
        value              = -1;
        if (middle) {
            s.middle = c;
            return i + 1 == end;
        }
    }
    return true;
}

// Where the thing that starts here ends: an escape sequence, or a letter outside ASCII. Null: not all of it is here.
static const char* endOf(const char* at, const char* end) {
    const unsigned char c = *at;
    const char*         p = at + 1;
    if (c == 0x1b) {
        if (p == end)
            return nullptr;
        if (*p != '[')
            return p + (*p >= 0x20 && *p < 0x7f);
        for (++p; p < end && ((*p >= 0x20 && *p < 0x40) || control(*p));)
            ++p;
        return p == end ? nullptr : p + last(*p);
    }
    const char* full = at + (c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : 2);
    while (p < end && p < full && (*p & 0xc0) == 0x80)
        ++p;
    return p == end && p < full ? nullptr : p;
}

// Whether libvterm gets an escape sequence as it is. A lone ESC never: it would lie in wait for the next letter.
bool Sieve::take(const char* from, const char* to) {
    if (to - from == 1)
        return false;
    if (from[1] != '[')
        return !escape(from[1]);
    std::string text, inside; // control characters in the middle of a sequence are carried out, and it goes on
    for (const char* p = from; p < to; ++p)
        (control(*p) ? inside : text) += *p;
    if (!inside.empty())
        pass(inside.data(), inside.size());
    Sequence s;
    if (text.size() > LONGEST || text.size() < 3 || !read(text, s) || sequence(s) || s.count > ROOM)
        return false;
    if (inside.empty())
        return true;
    pass(text.data(), text.size());
    return false;
}

bool Sieve::letter(const char* from, const char* to) {
    const unsigned char first = *from;
    if (first == 0xc2 && to - from == 2 && static_cast<unsigned char>(from[1]) < 0xa0)
        return false; // a control character in disguise
    char32_t point = first & (0xff >> (to - from + 1));
    for (const char* p = from + 1; p < to; ++p)
        point = point << 6 | (*p & 0x3f);
    const auto kind = QChar::category(point);
    const bool mark = kind == QChar::Mark_NonSpacing || kind == QChar::Mark_Enclosing || kind == QChar::Other_Format;
    m_marks         = mark ? m_marks + 1 : 0;
    return m_marks <= MARKS;
}

void Sieve::feed(const char* data, size_t size) {
    std::string all;
    if (!m_held.empty()) {
        all = std::exchange(m_held, {}).append(data, size);
        data = all.data();
        size = all.size();
    }
    const char *end = data + size, *from = data;
    const auto  flush = [&](const char* to) {
        if (to > from)
            pass(from, size_t(to - from));
        from = to;
    };
    for (const char* p = data; p < end;) {
        const unsigned char c = *p;
        if (c != 0x1b && c < 0xc2) {
            if (c < 0x80)
                m_marks = 0;
            ++p;
            continue;
        }
        const char* next = endOf(p, end);
        if (!next && size_t(end - p) <= LONGEST) {
            flush(p);
            m_held.assign(p, end);
            return;
        }
        if (!next)
            next = end;
        if (c == 0x1b)
            flush(p);
        if (!(c == 0x1b ? take(p, next) : letter(p, next))) {
            flush(p);
            from = next;
        }
        p = next;
    }
    flush(end);
}
