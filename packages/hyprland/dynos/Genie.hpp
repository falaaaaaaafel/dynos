// Windows that shrink into the Dock and grow out of it again: the genie (a sheet that is drawn into a
// bottle), or a plain scale. It is photographed once, with its glass and its shadow, and that one picture is bent on a net of triangles:
// drawn anew in every frame, the glass of a large window took twice the time that a frame has.
#pragma once

#include "../render/transformer/Transformer.hpp"
#include "../render/pass/PassElement.hpp"
#include "../render/gl/GLFramebuffer.hpp"
#include "../helpers/DeformableMesh.hpp"

#include <chrono>
#include <functional>
#include <optional>
#include <vector>

namespace Dynos {
    enum eDockEffect : uint8_t {
        DOCK_EFFECT_NONE = 0,
        DOCK_EFFECT_GENIE,
        DOCK_EFFECT_SCALE,
    };

    // The shape of the window on its way. Nothing in here knows where the pixels come from.
    struct SGenieShape {
        CBox     from; // the window
        CBox     to;   // its place in the Dock
        double   progress = 0;

        // Where a point of the window is now; u and v go from 0 to 1.
        Vector2D point(double u, double v) const;
        CBox     extents() const;
        double   alpha() const;

        eDockEffect effect = DOCK_EFFECT_GENIE;
    };

    // The window itself on the monitor, without its shadow, in pixels.
    struct SBody {
        CBox  box;
        float round = 0, power = 2;
    };
    using Picture = SP<Render::GL::CGLFramebuffer>;

    // For Renderer.cpp and ElementRenderer.cpp. A window that is asked to leave is photographed first; one that is on its way has no glass
    // of its own, and once there is a picture nothing else of it is drawn.
    enum eOnItsWay : uint8_t {
        HERE = 0,
        LEAVES,
        GOES,
        PICTURED,
    };
    eOnItsWay onItsWay(PHLWINDOW window);
    void      photograph(Render::CRenderContext& ctx, PHLWINDOW window, const SBody& body);
    bool      drawPicture(Render::CRenderContext& ctx, PHLWINDOW window, const CBox& where, const CRegion& damage);

    // Comes after the last part of a window that is about to leave, and takes what is on the screen there: the window with its glass.
    class CPhotograph : public IPassElement {
      public:
        CPhotograph(const SBody& body, std::function<void(Picture)> then) : m_body(body), m_then(std::move(then)) {}
        virtual std::vector<UP<IPassElement>> draw(Render::CRenderContext& ctx);
        virtual bool                          needsLiveBlur(Render::CRenderContext&) { return false; }
        virtual bool                          needsPrecomputeBlur(Render::CRenderContext&) { return false; }
        virtual const char*                   passName() { return "CPhotograph"; }
        virtual ePassElementType              type() { return EK_CUSTOM; }
        virtual bool                          undiscardable(Render::CRenderContext&) { return true; }
        // Also what windows in front hide has to be there: they stay, and this one goes out from under them.
        virtual bool                          disableSimplification(Render::CRenderContext&) { return true; }
        virtual std::optional<CBox>           boundingBox(Render::CRenderContext& ctx);

      private:
        SBody                        m_body;
        std::function<void(Picture)> m_then;
    };

    class CGenieTransformer : public Render::IWindowTransformer {
      public:
        // `into` the Dock or out of it. `then` runs once, when it is there.
        CGenieTransformer(PHLWINDOWREF window, const CBox& dock, bool into, eDockEffect effect, float seconds, float slower, std::function<void()> then, Picture seen = nullptr);
        virtual ~CGenieTransformer();

        virtual Render::SWindowTransformBuffer transform(Render::CRenderContext& ctx, const Render::SWindowTransformBuffer& in, const Render::SWindowTransformContext& context);
        virtual int                            priority() const;
        virtual bool                           active() const;
        virtual CBox                           transformedExtents(const CBox& currentBox) const;
        virtual CBox                           sourceBoxForOutput(const CBox& outputBox, const CBox& inputBox) const;
        virtual CBox                           transformBoxForDamage(const CBox& currentBox) const;

        // The other way around, from where it is now.
        void                                   turn(const CBox& dock, bool into, std::function<void()> then);
        // False when it is there.
        bool                                   tick();
        void                                   finish();
        // True when the picture is there. Then `draw` is all there is to do for the window.
        bool                                   ready() const;
        void                                   draw(Render::CRenderContext& ctx, const CBox& window, const CRegion& damage);
        void                                   setBody(const SBody& body);
        void                                   remember(Picture memory);
        Picture                                memory() const; // a tiny one: what stands for the glass when it comes back

      private:
        SGenieShape                            shape(const CBox& window, bool onMonitor) const;
        void                                   damage() const;
        double                                 lasts() const;
        std::vector<SMeshRenderVertex>         net(const SGenieShape& shape, const CBox& canvas, const CBox& window, double scale) const;
        void                                   take(Render::CRenderContext& ctx, const Render::SWindowTransformBuffer& in);

        PHLWINDOWREF                           m_window;
        CBox                                   m_dock; // on the desktop, not on the monitor
        bool                                   m_into = true;
        eDockEffect                            m_effect;
        float                                  m_wanted = 0, m_slower = 1;
        double                                 m_seconds = 0.5;
        std::function<void()>                  m_then;
        std::optional<std::chrono::steady_clock::time_point> m_start; // with the first picture, not before it
        int                                    m_waited = 0;
        double                                 m_gone = 0; // seconds of the way that are behind it at m_start
        SBody                                  m_body;
        Picture                                m_seen, m_picture, m_memory;
        CBox                                   m_photographed; // where m_picture was on the monitor, in pixels
        double                                 m_progress = 0; // 0: the window, 1: in the Dock
        bool                                   m_done     = false;
    };
}
