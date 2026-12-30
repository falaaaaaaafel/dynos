#include "Theme.hpp"

// { text, ground, cursor, selection, hit, current, named: [16 colours] }
Theme::Theme(const QVariantMap& from) {
    const auto colour = [&](const char* name, const char* otherwise) {
        const QColor c(from.value(QLatin1String(name)).toString());
        return c.isValid() ? c : QColor(otherwise);
    };
    palette.text   = colour("text", "#e8e8ea").rgb();
    palette.ground = colour("ground", "#1e1e20").rgb();
    palette.cursor = colour("cursor", "#e8e8ea").rgb();
    selection      = colour("selection", "#3f638b");
    hit            = colour("hit", "#6b5a1e");
    current        = colour("current", "#e0a526");
    const QStringList names = from.value("named").toStringList();
    static constexpr const char* plain[] = {"#000000", "#cd3131", "#0dbc79", "#e5e510", "#2472c8", "#bc3fbc", "#11a8cd", "#e5e5e5",
                                            "#666666", "#f14c4c", "#23d18b", "#f5f543", "#3b8eea", "#d670d6", "#29b8db", "#ffffff"};
    for (int i = 0; i < 16; ++i) {
        const QColor c(i < names.size() ? names[i] : QString());
        palette.named[i] = c.isValid() ? c.rgb() : QColor(plain[i]).rgb();
    }
    // The rest is the same in every terminal: a cube of 6×6×6 colours and 24 steps of grey.
    const auto step = [](int v) { return v ? 55 + 40 * v : 0; };
    for (int i = 0; i < 216; ++i)
        palette.named[16 + i] = qRgb(step(i / 36), step(i / 6 % 6), step(i % 6));
    for (int i = 0; i < 24; ++i)
        palette.named[232 + i] = qRgb(8 + 10 * i, 8 + 10 * i, 8 + 10 * i);
}
