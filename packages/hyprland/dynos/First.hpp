// Who is drawn first when an app keeps the processor and the graphics card busy. Without this they serve everybody in turn: a page that
// moves in a browser made the panels wait for their own pictures, and the desktop stuttered as soon as a browser was open.
//
// The compositor may go first if its program has the right to (CAP_SYS_NICE, given by the package; KWin has the same): its context for the
// graphics card asked for that all along, and the kernel refused without a word. The panels are programs of their own and get no right.
// But whoever goes first and waits for somebody takes them along: so a picture of a panel is waited for, on the graphics card, by a small
// piece of work of ours. That is done in a thread, because it takes a quarter of a millisecond.
#pragma once

#include <string>

class CWLSurfaceResource;
struct SSurfaceState;

namespace Dynos {
    void        startFirst(); // once the compositor has its context
    void        stopFirst();
    void        lift(CWLSurfaceResource& surface, SSurfaceState& state); // Compositor.cpp: what was drawn is waited for
    std::string sayFirst();
}
