// A JPEG that is turned, mirrored or cropped without unpacking it: its blocks stay as the camera wrote them, so nothing is lost and a
// large one is ready in a moment. How it is to be held is told by its orientation; a crop takes whole blocks away.
#pragma once
#include "Recipe.hpp"

#include <QByteArray>
#include <optional>

namespace Lossless {
    struct Way { QTransform turn; QRect kept; QSize stored; }; // from the pixels as they are stored to what is seen, and which of them stay
    // What the recipe comes to if it has only turns, mirrors and upright crops. `orientation` and `stored` are those of the file.
    std::optional<Way> way(const Recipe& recipe, const QSize& stored, int orientation);
    int        orientation(const QTransform& turn);            // 1 to 8, as cameras count them
    QTransform turning(int orientation, const QSize& stored);
    // Empty: it cannot be done, and has to be packed again. `place`: whether it goes on telling where it was taken.
    QByteArray saved(const QByteArray& jpeg, const Recipe& recipe, bool place = true, bool all = true);
    // The crop that is nearest to this one and can be had without loss; it moves by less than a block. The size stays.
    QRect      nearest(const QByteArray& jpeg, const Recipe& before, const QRect& crop);
}
