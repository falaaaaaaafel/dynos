#include "Ready.hpp"
#include "Kinds.hpp"

#include "../render/OpenGL.hpp"
#include "../version.h"

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>

using namespace Dynos;
using namespace Render;
using namespace Render::GL;

namespace {
    struct SReady {
        CKinds kinds;
        int    made = 0, late = 0;    // at the start, and when they were needed
        float  took = 0, longest = 0; // ms: all at the start, and one of the late ones
    };
    UP<SReady>      g_ready;
    Time::steady_tp g_asked;
    bool            g_own = false; // it is us who ask
}

static float since(const Time::steady_tp& then) {
    return std::chrono::duration<float, std::milli>(Time::steadyNow() - then).count();
}

static std::filesystem::path file() {
    const char *CACHE = getenv("XDG_CACHE_HOME"), *HOME = getenv("HOME");
    return std::filesystem::path(CACHE && *CACHE ? CACHE : std::string(HOME ? HOME : "") + "/.cache") / "hyprland" / "dynos-shaders";
}

static SKind kindOf(ePreparedFragmentShader shader, const SShaderVariant& v) {
    return {.shader = shader, .features = v.features, .from = static_cast<uint32_t>(v.sourceTF), .to = static_cast<uint32_t>(v.targetTF)};
}

// What every screen of dynOS needs sooner or later: windows with and without round corners, solid or not, with room around the app or
// not, and glass.
static std::vector<SKind> usual() {
    std::vector<SKind> out;
    const auto         ADD = [&](ePreparedFragmentShader shader, uint32_t features = 0) { out.push_back(kindOf(shader, {.features = static_cast<ShaderFeatureFlags>(features)})); };
    for (const uint32_t ROOM : {0, static_cast<int>(SH_FEAT_ROOM)})
        for (const uint32_t ROUND : {static_cast<int>(SH_FEAT_ROUNDING), 0})
            for (const uint32_t CLEAR : {static_cast<int>(SH_FEAT_RGBA), 0})
                ADD(SH_FRAG_SURFACE, ROOM | ROUND | CLEAR);
    ADD(SH_FRAG_QUAD);
    ADD(SH_FRAG_QUAD, SH_FEAT_ROUNDING);
    ADD(SH_FRAG_SHADOW, SH_FEAT_CM);
    for (const auto SHADER : {SH_FRAG_PASSTHRURGBA, SH_FRAG_GLASSGATHER, SH_FRAG_GLASSBLUR, SH_FRAG_GLASSLEVEL, SH_FRAG_GLASSRIM, SH_FRAG_GLASSPAINT, SH_FRAG_BLURPREPARE, SH_FRAG_BLUR1,
                              SH_FRAG_BLUR2, SH_FRAG_ACRYLICFINISH})
        ADD(SHADER);
    return out;
}

// All of them before the first picture, when nothing can stop moving yet. The driver keeps them: it takes long once, after an update.
static void makeAll() {
    const auto THEN = Time::steadyNow();
    g_pHyprOpenGL->makeEGLCurrent();
    if (!g_pHyprOpenGL->m_shadersInitialized && !g_pHyprOpenGL->initShaders())
        return;
    g_own = true;
    for (const auto& KIND : g_ready->kinds.all()) {
        if (KIND.shader >= SH_FRAG_LAST)
            continue;
        g_pHyprOpenGL->getShaderVariant(static_cast<ePreparedFragmentShader>(KIND.shader),
                                        {.features = static_cast<ShaderFeatureFlags>(KIND.features),
                                         .sourceTF = static_cast<NColorManagement::eTransferFunction>(KIND.from),
                                         .targetTF = static_cast<NColorManagement::eTransferFunction>(KIND.to)});
        g_ready->made++;
    }
    g_own         = false;
    g_ready->took = since(THEN);
}

void Dynos::startReady() {
    g_ready = makeUnique<SReady>(CKinds(std::format("{} {}", HYPRLAND_VERSION, static_cast<int>(SH_FRAG_LAST)), usual()));
    std::ifstream in(file());
    if (in) {
        std::stringstream text;
        text << in.rdbuf();
        g_ready->kinds.read(text.str());
    }
    makeAll();
}

void Dynos::stopReady() {
    g_ready.reset();
}

void Dynos::shaderAsked() {
    if (!g_own)
        g_asked = Time::steadyNow();
}

void Dynos::shaderMade(ePreparedFragmentShader shader, const SShaderVariant& kind) {
    if (!g_ready || g_own)
        return;
    g_ready->late++;
    g_ready->longest = std::max(g_ready->longest, since(g_asked));
    const auto LINE = g_ready->kinds.met(kindOf(shader, kind));
    if (LINE.empty())
        return;
    // Once for each kind in the life of this version.
    std::error_code ec;
    std::filesystem::create_directories(file().parent_path(), ec);
    std::string first;
    std::getline(std::ifstream(file()), first);
    const bool    SAME = first == g_ready->kinds.version();
    std::ofstream out(file(), SAME ? std::ios::app : std::ios::trunc);
    if (!SAME)
        out << g_ready->kinds.version() << "\n";
    out << LINE;
}

std::string Dynos::sayReady() {
    if (!g_ready)
        return "";
    return std::format("shaders: {} made before the first picture in {:.0f} ms, {} when they were needed, the longest of those {:.1f} ms", g_ready->made, g_ready->took, g_ready->late,
                       g_ready->longest);
}
