// The shaders of windows that are not there yet, made before the first picture (Kinds.hpp says why).
#pragma once

#include "../render/ShaderLoader.hpp"

#include <string>

namespace Dynos {
    void        startReady(); // after the settings are read
    void        stopReady();

    // OpenGL.cpp: a shader is asked for, and one was made because it was not there.
    void        shaderAsked();
    void        shaderMade(Render::ePreparedFragmentShader shader, const Render::SShaderVariant& kind);

    std::string sayReady(); // for `hyprctl dynos first`
}
