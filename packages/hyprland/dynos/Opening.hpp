#pragma once
// How a window begins to open. Its goal is set first and stays true: setValueAndWarp(from) makes the first size the goal for a
// moment and tells everybody about it. A title bar that needs another height at that size then asks for the window's place again,
// which starts the way to the full size inside of the warp, and the end of the warp stops it: the window stays at 80 % for ever,
// with too few dots, and a click lands beside what is seen. Windows apps did so.

namespace Dynos {
    // A value that does not move is where it should be, whoever stopped it.
    template <class Var>
    void rest(Var& var) {
        if (!var.isBeingAnimated() && !(var.value() == var.goal())) {
            const auto GOAL = var.goal();
            var.setValueAndWarp(GOAL);
        }
    }

    template <class Var, class Value>
    void open(Var& var, const Value& from, const Value& to) {
        var = to;
        var.setValue(from);
        rest(var);
    }
}
