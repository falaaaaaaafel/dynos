// What Photon adds to a QML engine; the program and the tests do it in the same way.
#pragma once
#include "Photon.hpp"

class QQmlEngine;

namespace Types {
    void    beforeQt();                                        // before there is an application: Qt has to draw with OpenGL
    Photon* add(QQmlEngine& engine, const QString& folder);    // `folder`: of the app's QML
}
