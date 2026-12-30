// Windows that shrink into the Dock and grow out of it again: the genie (a sheet that is drawn into a
// bottle), or a plain scale. The window is one picture on a net of triangles, as with Hyprland's wobble.
#pragma once

#include "../render/transformer/Transformer.hpp"
#include "../helpers/DeformableMesh.hpp"

#include <chrono>
#include <functional>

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

        // The Dock pulls with six times the gravity of the desktop. First the near edge falls, and when half of its way
        // is behind it, the far edge follows. Out of the Dock is the same film backwards: thrown up, it stops at its place.
        struct SFall {
            double first = 1, delay = 0, last = 1; // seconds
            double whole() const {
                return delay + last;
            }
        };
        SFall fall() const;
        eDockEffect effect = DOCK_EFFECT_GENIE;
        double      pull   = 6 * 9.80665 * 140; // px/s²
    };

    class CGenieTransformer : public Render::IWindowTransformer {
      public:
        // `into` the Dock or out of it. `then` runs once, when it is there.
        CGenieTransformer(PHLWINDOWREF window, const CBox& dock, bool into, eDockEffect effect, float seconds, float slower, std::function<void()> then);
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

      private:
        SGenieShape                            shape(const CBox& window, bool onMonitor) const;
        void                                   damage() const;
        double                                 lasts() const;

        PHLWINDOWREF                           m_window;
        CBox                                   m_dock; // on the desktop, not on the monitor
        bool                                   m_into = true;
        eDockEffect                            m_effect;
        float                                  m_wanted = 0, m_slower = 1;
        double                                 m_seconds = 0.5;
        std::function<void()>                  m_then;
        std::chrono::steady_clock::time_point  m_start;
        double                                 m_progress = 0; // 0: the window, 1: in the Dock
        bool                                   m_done     = false;
    };
}
