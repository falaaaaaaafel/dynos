// What a Term knows of the text: what is selected, what is found, and the commands in it.
#include "Paper.hpp"
#include "Term.hpp"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <cmath>

QString Term::selected() const {
    const Range& r = m_page.selection;
    if (!m_session || !r.there())
        return {};
    const Paper paper(m_session->screen());
    if (!r.block)
        return paper.text(r.from, r.to);
    QStringList rows;
    for (qint64 row = paper.rowOf(r.from), last = paper.rowOf(r.to); row <= last; ++row) {
        QString part = paper.text(paper.at(row, r.left), paper.at(row, r.right));
        while (part.endsWith(' '))
            part.chop(1);
        rows << part;
    }
    return rows.join('\n');
}

void Term::copy(bool coloured) {
    const QString text = selected();
    if (text.isEmpty())
        return;
    auto* data = new QMimeData;
    data->setText(text);
    if (coloured && !m_page.selection.block)
        data->setHtml(Paper(m_session->screen()).html(m_page.selection.from, m_page.selection.to, m_page.theme.palette));
    QGuiApplication::clipboard()->setMimeData(data);
}

// ---- searching -----------------------------------------------------------------------------------------------
void Term::look(const QString& what, bool pattern, bool exactCase) {
    m_page.current = {};
    m_wrong.clear();
    if (what.isEmpty())
        m_finder.stop();
    else {
        m_wrong = m_finder.look(what, pattern, exactCase);
        m_seek.start(0, this);
    }
    redo();
    emit foundChanged();
}

QVariantMap Term::found() const {
    const auto& hits = m_finder.hits();
    const auto  at   = std::lower_bound(hits.begin(), hits.end(), m_page.current);
    const bool  is   = at != hits.end() && at->from == m_page.current.from;
    return {{"count", int(hits.size())}, {"at", is ? int(at - hits.begin()) + 1 : 0}, {"busy", m_seek.isActive()}, {"wrong", m_wrong}};
}

double Term::showing(const Paper& paper, qint64 row) const {
    const double high = cell().height(), y = double(row) * high;
    if (y >= m_position && y + high <= m_position + m_grid.height() * high)
        return m_position;                         // it is seen already
    return std::clamp(std::floor(double(row) - m_grid.height() / 3.0) * high, 0.0, std::max(0.0, double(paper.rows() - m_grid.height()) * high));
}

double Term::step(int way) {
    const auto& hits = m_finder.hits();
    if (hits.empty() || !m_session)
        return -1;
    const Paper paper(m_session->screen());
    auto        at = std::lower_bound(hits.begin(), hits.end(), m_page.current);
    if (!m_page.current.from.there()) {            // the first: the nearest one above the lower edge
        at = std::upper_bound(hits.begin(), hits.end(), Hit{paper.at(m_first + m_grid.height() - 1, m_grid.width()), 0});
        at = at == hits.begin() ? hits.end() - 1 : at - 1;
    } else if (way > 0)
        at = at == hits.end() || at + 1 == hits.end() ? hits.begin() : at + (at->from == m_page.current.from);
    else
        at = at == hits.begin() ? hits.end() - 1 : at - 1;
    m_page.current = *at;
    if (paper.hidden(at->from.line))               // it is in an output that is folded
        for (const Command& c : m_session->screen().commands())
            if (c.done() && c.output.line <= at->from.line && at->from.line < c.end.line)
                fold(double(c.prompt.line));
    redo();
    emit foundChanged();
    const Paper now(m_session->screen());
    return showing(now, now.rowOf(m_page.current.from));
}

// ---- commands -----------------------------------------------------------------------------------------------
const Command* Term::commandAt(double line) const {
    if (!m_session)
        return nullptr;
    const auto& all = m_session->screen().commands();
    const auto  it  = std::lower_bound(all.begin(), all.end(), qint64(line), [](const Command& c, qint64 l) { return c.prompt.line < l; });
    return it != all.end() && it->prompt.line == qint64(line) ? &*it : nullptr;
}

QString Term::output(double line) const {
    const Command* c = commandAt(line);
    if (!c || !c->ran())
        return {};
    const Paper paper(m_session->screen());
    return paper.text(c->output, c->done() ? c->end : Place{paper.end(), 0});
}

void Term::selectOutput(double line) {
    if (const Command* c = commandAt(line); c && c->ran())
        setSelection({c->output, c->done() ? c->end : Place{Paper(m_session->screen()).end(), 0}});
}

void Term::fold(double line) {
    const Command* c = commandAt(line);
    if (!c || !c->done())
        return;
    m_session->screen().fold(c->output.line, c->end.line, !Paper(m_session->screen()).hidden(c->output.line));
    m_scrolled = true;
    redo();
}

double Term::prompt(int way) const {
    if (!m_session || full())
        return -1;
    const Paper  paper(m_session->screen());
    const double high = cell().height();
    const auto&  all  = m_session->screen().commands();
    const auto   there = [&](const Command& c) { return double(paper.rowOf(c.prompt)) * high; };
    if (way < 0) {
        for (auto c = all.rbegin(); c != all.rend() && c->prompt.line >= paper.first(); ++c)
            if (there(*c) < m_position - 1)
                return there(*c);
        return 0;
    }
    for (const Command& c : all)
        if (c.prompt.line >= paper.first() && there(c) > m_position + 1)
            return std::min(there(c), m_limit);
    return m_limit;
}
