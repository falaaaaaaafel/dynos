// Reads the words in a picture, on this computer and without a network. All of tesseract is behind this.
#pragma once
#include "Words.hpp"

#include <QImage>
#include <functional>

namespace Reader {
    QStringList languages();                                   // that are installed: "eng", "ind"
    bool        ready();
    // `scale`: pixels to a unit of the page. The places of the words come back in units.
    Words read(const QImage& image, double scale, const std::function<bool()>& stop = {}, const std::function<void(double)>& progress = {});
    void  rest();                                              // gives back the hundred megabytes that a reader holds
}
