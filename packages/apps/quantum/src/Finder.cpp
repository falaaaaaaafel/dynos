#include "Finder.hpp"

#include <QElapsedTimer>
#include <algorithm>

QString Finder::look(const QString& what, bool pattern, bool exactCase) {
    stop();
    m_what = QRegularExpression(pattern ? what : QRegularExpression::escape(what),
                                QRegularExpression::UseUnicodePropertiesOption | (exactCase ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption));
    if (what.isEmpty())
        return {};
    if (!m_what.isValid())
        return m_what.errorString();
    m_active = true;
    return {};
}

void Finder::stop() {
    m_hits.clear();
    m_active = false;
    m_next = m_live = -1;
}

void Finder::search(const Paper& paper, qint64 line, std::vector<Hit>& out) const {
    const Reading r = paper.reading(line);
    for (auto it = m_what.globalMatch(r.text); it.hasNext();) {
        const auto m = it.next();
        if (m.capturedLength())
            out.push_back({{line, r.cell[m.capturedStart()]}, r.cell[m.capturedEnd()] - r.cell[m.capturedStart()]});
    }
}

bool Finder::step(const Screen& screen, int milliseconds) {
    if (!m_active)
        return false;
    QElapsedTimer    clock;
    clock.start();
    const Paper      paper(screen);
    std::vector<Hit> found;
    if (m_live < 0 || m_seen != screen.version()) {        // what is on the screen may have changed
        const qint64 from = m_live < 0 ? screen.place(0, 0).line : m_live;
        if (m_live < 0)
            m_next = from - 1;
        m_hits.erase(std::lower_bound(m_hits.begin(), m_hits.end(), Hit{{from, 0}}), m_hits.end());
        m_hits.erase(m_hits.begin(), std::lower_bound(m_hits.begin(), m_hits.end(), Hit{{paper.first(), 0}}));
        for (qint64 line = std::max(from, paper.first()); line < paper.end(); ++line)
            search(paper, line, m_hits);
        m_live = screen.place(0, 0).line;
        m_seen = screen.version();
    }
    // Found from below to above, a line at a time, and put in front in one go.
    for (; m_next >= paper.first() && m_hits.size() + found.size() < MOST && clock.elapsed() < milliseconds; --m_next) {
        const size_t old = found.size();
        search(paper, m_next, found);
        std::reverse(found.begin() + old, found.end());
    }
    m_hits.insert(m_hits.begin(), found.rbegin(), found.rend());
    return m_next >= paper.first() && m_hits.size() < MOST;
}
