// What the user has set, as the page needs it. The themes themselves are data: qml/themes.js.
#pragma once
#include "Screen.hpp"
#include <QColor>
#include <QVariantMap>

struct Theme {
    Palette palette;
    QColor  selection, hit, current;     // of what is found, and the one that is looked at
    explicit Theme(const QVariantMap& from = {});
};
