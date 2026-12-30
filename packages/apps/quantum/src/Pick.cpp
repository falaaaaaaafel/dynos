#include "Pick.hpp"

#include <QRegularExpression>

static bool inWord(QChar c) { return c.isLetterOrNumber() || c.isMark() || c.isSurrogate() || c == '_' || c == '-'; }

Pick wordAt(const QString& line, int at) {
    if (at < 0 || at >= line.size())
        return {};
    int from = at, to = at + 1;
    if (inWord(line[at])) {
        while (from > 0 && inWord(line[from - 1])) --from;
        while (to < line.size() && inWord(line[to])) ++to;
    } else {                        // a row of the same: ===== or spaces
        while (from > 0 && line[from - 1] == line[at]) --from;
        while (to < line.size() && line[to] == line[at]) ++to;
    }
    return {Pick::Word, from, to, line.mid(from, to - from)};
}

// What ends a sentence does not belong to a link, and a bracket only if it was opened inside.
static int trimmed(const QString& line, int from, int to) {
    static const QString ends = ".,;:!?'\"`>";
    while (to > from) {
        const QChar c = line[to - 1];
        const auto  part = QStringView(line).sliced(from, to - from);
        const bool  loose = (c == ')' && part.count('(') < part.count(')')) || (c == ']' && part.count('[') < part.count(']')) || (c == '}' && part.count('{') < part.count('}'));
        if (!ends.contains(c) && !loose)
            break;
        --to;
    }
    return to;
}

Pick thingAt(const QString& line, int at) {
    static const QRegularExpression link(R"((?:https?|ftp|file)://[^\s<>"'`|\\^]+|mailto:[^\s<>"'`]+@[^\s<>"'`]+)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression file(R"((?:~|\.{1,2})?/?[^\s:"'`<>|()\[\]{}=,;*]*[/.][^\s:"'`<>|()\[\]{}=,;*]*(?::(\d+)(?::(\d+))?)?)");
    static const QRegularExpression number(R"((?<![\w.])[-+−]?\d[\d,]*(?:\.\d+)?(?:[eE][-+]?\d+)?\s?(?:°?[A-Za-zμ°]{1,5}(?:/[a-z]{1,2})?[²³]?)?(?![\w/]))");
    if (at < 0 || at >= line.size())
        return {};
    for (auto it = link.globalMatch(line); it.hasNext();) {
        const auto m  = it.next();
        const int  to = trimmed(line, int(m.capturedStart()), int(m.capturedEnd()));
        if (at >= m.capturedStart() && at < to)
            return {Pick::Link, int(m.capturedStart()), to, line.mid(m.capturedStart(), to - m.capturedStart())};
    }
    for (auto it = number.globalMatch(line); it.hasNext();) {
        const auto m = it.next();
        if (at >= m.capturedStart() && at < m.capturedEnd())
            return {Pick::Number, int(m.capturedStart()), int(m.capturedEnd()), m.captured()};
    }
    for (auto it = file.globalMatch(line); it.hasNext();) {
        const auto m = it.next();
        if (at < m.capturedStart() || at >= m.capturedEnd())
            continue;
        const int  place = m.hasCaptured(1) ? int(m.capturedStart(1)) - 1 : -1;
        const int  from = int(m.capturedStart()), to = place > 0 ? int(m.capturedEnd()) : trimmed(line, from, int(m.capturedEnd()));
        const auto text = line.mid(from, (place > 0 ? place : to) - from);
        if (at < to && text.contains(QRegularExpression("[/.].*[^./]|[^./].*[/.]")))
            return {Pick::File, from, to, text, m.captured(1).toInt(), m.captured(2).toInt()};
    }
    return {};
}
