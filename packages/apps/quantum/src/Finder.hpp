// Looks for a pattern in everything a session has said, a few milliseconds at a time, the newest first.
#pragma once
#include "Paper.hpp"
#include <QRegularExpression>

struct Hit {
    Place from;
    int   cells = 0;
    Place to() const { return {from.line, from.cell + cells}; }
    bool  operator<(const Hit& o) const { return from < o.from; }
};

class Finder {
  public:
    static constexpr size_t MOST = 100000;                // hits

    QString look(const QString& what, bool pattern, bool exactCase); // gives what is wrong with the pattern
    void    stop();
    bool    active() const { return m_active; }
    bool    step(const Screen& screen, int milliseconds); // true: there is more to do
    const std::vector<Hit>& hits() const { return m_hits; } // in the order of the text

  private:
    void               search(const Paper& paper, qint64 line, std::vector<Hit>& out) const;
    QRegularExpression m_what;
    std::vector<Hit>   m_hits;
    bool               m_active = false;
    qint64             m_next = -1;                       // goes up from here, to the oldest line
    qint64             m_live = -1;                       // from here on lines may still change
    quint64            m_seen = 0;
};
