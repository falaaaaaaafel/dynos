#include "Cells.hpp"

#include <QHash>

// Letters with marks are few in number, so each kind is kept once, for all sessions. The limit is for a program that
// makes them up: past it the marks are dropped.
static constexpr int      MOST = 1 << 16;
static QHash<QString, char32_t> known;
static std::vector<QString>     groups;

char32_t Rune::of(const uint32_t* points, int count) {
    const auto fair = [](uint32_t p) { return p > 0x10FFFF || p < 0x20 ? 0xFFFD : p; };
    if (count == 1)
        return fair(points[0]);
    QString text;
    for (int i = 0; i < count; ++i)
        text += QString::fromUcs4(reinterpret_cast<const char32_t*>(points) + i, 1);
    if (const auto it = known.constFind(text); it != known.cend())
        return *it;
    if (groups.size() >= MOST)
        return fair(points[0]);
    groups.push_back(text);
    return known[text] = GROUP | char32_t(groups.size() - 1);
}

QString Rune::text(char32_t rune) {
    if (rune == EMPTY || rune == TAIL)
        return {};
    return rune & GROUP ? groups[rune & ~GROUP] : QString::fromUcs4(&rune, 1);
}
