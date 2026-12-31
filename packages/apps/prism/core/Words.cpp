#include "Words.hpp"

#include <QSet>
#include <QTransform>
#include <algorithm>
#include <cmath>

Words::Words(QList<Word> words) : m_words(std::move(words)) {
    m_words.removeIf([](const Word& w) { return w.text.isEmpty(); });
    for (int i = 0; i < m_words.size(); ++i) {
        const auto& w = m_words[i];
        m_starts << int(m_text.size());
        m_text += w.text;
        m_owner.insert(m_owner.size(), w.text.size(), i);
        const bool last = i + 1 == m_words.size();
        if (!last && !sameLine(i, i + 1)) {
            m_text += '\n';
            m_owner << -1;
        } else if (!last && w.space) {
            m_text += ' ';
            m_owner << -1;
        }
    }
}

// Columns are found by what lies between them: a gap that no word reaches into, as wide as a line is high, along several lines that
// each have some words on both sides. A table has gaps too, but only a word or two between them; it is read by its rows.
namespace {
    using Span = std::pair<double, double>;
    struct Columns {
        const QList<Words::Word>& all;
        double                    high;                        // of a line
        bool                      leftwards;                   // as Arabic and Hebrew are read
        QList<int>                order;

        // Which gaps are left when one more band of words lies in the way.
        static QList<Span> cut(const QList<Span>& gaps, const QList<Span>& taken, double least) {
            QList<Span> left;
            for (auto g : gaps) {
                for (const auto& t : taken) {
                    if (t.second <= g.first || t.first >= g.second) continue;
                    if (t.first - g.first >= least) left << Span{g.first, t.first};
                    g.first = std::max(g.first, t.second);
                }
                if (g.second - g.first >= least) left << g;
            }
            return left;
        }
        bool prose(const QList<int>& some, double at) const {  // on both sides of it: three lines or more, with three words or more in most
            for (const bool right : {false, true}) {
                QList<double> lines;
                int           words = 0;
                for (const int i : some)
                    if ((all[i].box.center().x() > at) == right) {
                        ++words;
                        const double y = all[i].box.center().y();
                        if (std::none_of(lines.begin(), lines.end(), [&](double l) { return std::abs(l - y) < high * 0.5; })) lines << y;
                    }
                if (lines.size() < 3 || words < lines.size() * 3) return false;
            }
            return true;
        }
        void take(const QList<int>& some, int deep = 0) {      // `some`: in the order that they had
            const auto keep = [&] { order += some; };
            if (some.size() < 18 || deep > 8) return keep();
            // Bands: what stands side by side, one below the other.
            auto down = some;
            std::stable_sort(down.begin(), down.end(), [&](int a, int b) { return all[a].box.center().y() < all[b].box.center().y(); });
            struct Band { double y; QList<int> words; QList<Span> taken; };
            QList<Band> bands;
            for (const int i : down) {
                const auto&  b = all[i].box;
                const double y = b.center().y();
                if (bands.isEmpty() || y - bands.last().y > high * 0.5) bands << Band{y, {}, {}};
                bands.last().words << i;
                bands.last().taken << Span{b.left(), b.right()};
            }
            for (auto& b : bands) std::sort(b.taken.begin(), b.taken.end());
            double from = INFINITY, to = -INFINITY;
            for (const int i : some) { from = std::min(from, all[i].box.left()); to = std::max(to, all[i].box.right()); }
            // The longest run of bands with one gap through all of them.
            qsizetype first = -1, last = -1, most = 0;
            double    at = 0;
            for (qsizetype i = 0; i < bands.size() && most * 2 <= some.size(); ++i) { // no other can be longer than half of them
                QList<Span> gaps{{from, to}};
                QList<int>  run;
                qsizetype   j = i;
                for (; j < bands.size(); ++j) {
                    const auto now = cut(gaps, bands[j].taken, high);
                    if (now.isEmpty()) break;
                    gaps = now;
                    run += bands[j].words;
                }
                if (run.size() <= most) continue;
                std::sort(gaps.begin(), gaps.end(), [](const Span& a, const Span& b) { return a.second - a.first > b.second - b.first; }); // the widest first
                for (const auto& g : gaps)
                    if (const double m = (g.first + g.second) / 2; m > from + high && m < to - high && prose(run, m)) {
                        first = i;
                        last  = j - 1;
                        at    = m;
                        most  = run.size();
                        break;
                    }
            }
            if (first < 0) return keep();
            QSet<int> above, below, near, far;
            for (qsizetype i = 0; i < bands.size(); ++i)
                for (const int w : bands[i].words) (i < first ? above : i > last ? below : (all[w].box.center().x() < at) != leftwards ? near : far) << w;
            for (const auto* part : {&above, &near, &far, &below}) {
                QList<int> in;
                for (const int i : some) if (part->contains(i)) in << i;
                if (!in.isEmpty()) take(in, deep + 1);
            }
        }
    };
}
QList<Words::Word> Words::inColumns(QList<Word> words) {
    if (words.size() < 18)
        return words;
    QList<double> heights;
    int           upright = 0, back = 0;
    for (const auto& w : words) {
        heights << w.box.height();
        upright += w.text.size() < 3 || w.box.width() > w.box.height();
        back += !w.text.isEmpty() && (w.text[0].direction() == QChar::DirR || w.text[0].direction() == QChar::DirAL);
    }
    if (upright * 10 < words.size() * 8)                       // lines that run down the page
        return words;
    std::nth_element(heights.begin(), heights.begin() + heights.size() / 2, heights.end());
    Columns c{words, std::max(1., heights[heights.size() / 2]), back * 2 > words.size(), {}};
    QList<int> all;
    for (int i = 0; i < words.size(); ++i) all << i;
    c.take(all);
    QList<Word> sorted;
    for (const int i : c.order) sorted << words[i];
    return sorted;
}

bool Words::sameLine(int a, int b) const {
    const auto&  p = m_words[a].box;
    const auto&  q = m_words[b].box;
    const double both = std::min(p.bottom(), q.bottom()) - std::max(p.top(), q.top());
    return both > 0.4 * std::min(p.height(), q.height()) && q.left() > p.left() - p.height() * 0.5 && q.left() - p.right() < 4 * std::max(p.height(), q.height());
}

QRectF Words::letter(int at) const {
    const int i = at >= 0 && at < m_owner.size() ? m_owner[at] : -1;
    if (i < 0)
        return {};
    const auto& w = m_words[i];
    const int   k = at - m_starts[i];
    if (w.letters.size() == w.text.size())
        return w.letters[k];
    const double wide = w.box.width() / double(w.text.size());
    return {w.box.x() + wide * k, w.box.y(), wide, w.box.height()};
}

bool Words::over(const QPointF& p) const {
    return std::any_of(m_words.begin(), m_words.end(), [&](const Word& w) { return w.box.adjusted(-1, -1, 1, 1).contains(p); });
}

int Words::at(const QPointF& p, bool near) const {
    int    best = -1;
    double far  = INFINITY;
    for (int i = 0; i < m_words.size(); ++i) {
        const auto&  b = m_words[i].box;
        const double dx = std::max({b.left() - p.x(), 0., p.x() - b.right()}), dy = std::max({b.top() - p.y(), 0., p.y() - b.bottom()});
        const double d = dx + 3 * dy;                            // rather the same line than the nearer one
        if (d < far) {
            far  = d;
            best = i;
        }
    }
    if (best < 0 || (!near && far > 2))
        return -1;
    const int from = m_starts[best], count = int(m_words[best].text.size());
    for (int k = 0; k < count; ++k)
        if (p.x() < letter(from + k).center().x())
            return from + k;
    return from + count;
}

QString Words::between(int from, int to) const {
    from = std::clamp(from, 0, size());
    to   = std::clamp(to, 0, size());
    if (from > to)
        std::swap(from, to);
    QString all = m_text.mid(from, to - from);
    for (qsizetype i = 1; i + 1 < all.size(); ++i)               // "photo-\ngraph" was one word
        if (all[i] == '\n' && (all[i - 1] == '-' || all[i - 1] == QChar(0xad)) && i > 1 && all[i - 2].isLetter() && all[i + 1].isLower()) {
            all.remove(i - 1, 2);
            i -= 2;
        }
    return all;
}

QList<QRectF> Words::marks(int from, int to) const {
    if (from > to)
        std::swap(from, to);
    QList<QRectF> all;
    int           before = -1;
    for (int at = std::max(0, from); at < std::min(to, size()); ++at) {
        const int i = m_owner[at];
        if (i < 0)
            continue;
        auto box = letter(at);
        // A line's letters differ in height; what is chosen looks better in one.
        box.setTop(m_words[i].box.top());
        box.setBottom(m_words[i].box.bottom());
        if (!all.isEmpty() && before >= 0 && (before == i || sameLine(before, i)))
            all.last() = all.last().united(box);
        else
            all << box;
        before = i;
    }
    return all;
}

std::pair<int, int> Words::word(int at) const {
    if (m_owner.isEmpty())
        return {0, 0};
    at = std::clamp(at, 0, size() - 1);
    if (m_owner[at] < 0)
        at = std::max(0, at - 1);
    // What a writer calls a word: without the full stop behind it.
    const auto part = [&](int i) { return i >= 0 && i < size() && m_owner[i] >= 0 && (m_text[i].isLetterOrNumber() || m_text[i].isMark() || m_text[i] == '\'' || m_text[i] == QChar(0x2019) || m_text[i] == '_'); };
    if (!part(at))
        return {at, at + 1};
    int a = at, b = at + 1;
    while (part(a - 1)) --a;
    while (part(b)) ++b;
    return {a, b};
}
std::pair<int, int> Words::line(int at) const {
    if (m_text.isEmpty())
        return {0, 0};
    at = std::clamp(at, 0, size() - 1);
    if (m_text[at] == '\n' && at > 0)
        --at;
    int a = at, b = at;
    while (a > 0 && m_text[a - 1] != '\n') --a;
    while (b < size() && m_text[b] != '\n') ++b;
    return {a, b};
}
std::pair<int, int> Words::paragraph(int at) const {
    auto       is   = line(at);
    const auto box  = [&](const std::pair<int, int>& l) { QRectF all; for (const auto& r : marks(l.first, l.second)) all = all.united(r); return all; };
    const auto ties = [&](const QRectF& upper, const QRectF& lower) { return lower.top() - upper.bottom() < 0.8 * std::min(upper.height(), lower.height()) && lower.top() > upper.top() && std::abs(upper.height() - lower.height()) < 0.35 * upper.height() && upper.left() < lower.right() && lower.left() < upper.right(); };
    while (is.first > 1) {
        const auto above = line(is.first - 1 - (is.first > 1 ? 1 : 0));
        if (above.first >= is.first || !ties(box(above), box(line(is.first))))
            break;
        is.first = above.first;
    }
    while (is.second + 1 < size()) {
        const auto below = line(is.second + 1);
        if (below.second <= is.second || !ties(box(line(is.second - 1)), box(below)))
            break;
        is.second = below.second;
    }
    return is;
}

QString Words::plain(const QString& s, bool caseMatters, bool accentsMatter) {
    QString out;                                                 // as long as s, letter for letter
    out.reserve(s.size());
    for (const QChar c : s) {
        QChar p = c;
        if (c == '\n')
            p = ' ';
        else if (c == QChar(0x2019) || c == QChar(0x2018))
            p = '\'';
        else if (c == QChar(0x201c) || c == QChar(0x201d))
            p = '"';
        else if (!accentsMatter)
            if (const auto apart = QString(c).normalized(QString::NormalizationForm_KD); !apart.isEmpty() && !apart[0].isSpace())
                p = apart[0];
        out += caseMatters ? p : p.toCaseFolded();
    }
    return out;
}

QList<Words::Hit> Words::find(const QString& what, const Rules& rules, int most) const { return search(m_text, what, rules, most); }
QList<Words::Hit> Words::search(const QString& text, const QString& what, const Rules& rules, int most) {
    QList<Hit> all;
    const auto sought = plain(what.simplified(), rules.caseMatters, rules.accentsMatter);
    if (sought.isEmpty())
        return all;
    // Words that were broken at the end of a line are found whole: `where` leads back from the text without breaks.
    const auto page = plain(text, rules.caseMatters, rules.accentsMatter);
    QString    flat;
    QList<int> where;
    for (int i = 0; i < page.size(); ++i) {
        if ((text[i] == '-' || text[i] == QChar(0xad)) && i + 2 < page.size() && i > 0 && text[i + 1] == '\n' && text[i - 1].isLetter() && text[i + 2].isLower()) {
            ++i;
            continue;
        }
        flat += page[i];
        where << i;
    }
    for (qsizetype at = flat.indexOf(sought); at >= 0 && all.size() < most; at = flat.indexOf(sought, at + 1)) {
        const auto end = at + sought.size();
        if (rules.wholeWords && ((at > 0 && flat[at - 1].isLetterOrNumber() && sought[0].isLetterOrNumber()) || (end < flat.size() && flat[end].isLetterOrNumber() && sought.back().isLetterOrNumber())))
            continue;
        const int from = where[at], to = where[end - 1] + 1;
        int       a = std::max(0, from - 32), b = std::min(int(text.size()), to + 48);
        while (a > 0 && a < from && !text[a - 1].isSpace()) ++a;
        while (b < text.size() && b > to && !text[b].isSpace()) --b;
        all << Hit{from, to - from, text.mid(a, from - a).replace('\n', ' '), text.mid(from, to - from).replace('\n', ' '), text.mid(to, b - to).replace('\n', ' ')};
    }
    return all;
}

QString Words::inside(const QRectF& area) const {
    QString all;
    int     before = -1;
    for (int i = 0; i < m_words.size(); ++i) {
        QString part;
        for (int k = 0; k < m_words[i].text.size(); ++k)
            if (area.contains(letter(m_starts[i] + k).center()))
                part += m_words[i].text[k];
        if (part.isEmpty())
            continue;
        if (before >= 0)
            all += sameLine(before, i) ? (m_words[before].space ? QStringLiteral(" ") : QString()) : QStringLiteral("\n");
        all += part;
        before = i;
    }
    return all;
}
QList<QRectF> Words::marksInside(const QRectF& area) const {
    QList<QRectF> all;
    int           before = -1;
    for (int at = 0; at < size(); ++at) {
        const int i = m_owner[at];
        if (i < 0 || !area.contains(letter(at).center()))
            continue;
        auto box = letter(at);
        box.setTop(m_words[i].box.top());
        box.setBottom(m_words[i].box.bottom());
        if (!all.isEmpty() && before >= 0 && (before == i || sameLine(before, i)))
            all.last() = all.last().united(box);
        else
            all << box;
        before = i;
    }
    return all;
}

Words Words::without(const QList<QRectF>& areas) const {
    auto left = m_words;
    left.removeIf([&](const Word& w) { return std::any_of(areas.begin(), areas.end(), [&](const QRectF& a) { return a.intersects(w.box); }); });
    return Words(std::move(left));
}

Words Words::moved(const QTransform& by) const {
    auto all = m_words;
    for (auto& w : all) {
        w.box = by.mapRect(w.box);
        for (auto& l : w.letters)
            l = by.mapRect(l);
    }
    return Words(std::move(all));
}
