// Fn and Command call Dynio, and nothing else does.
#include "Call.hpp"
#include <iostream>
#include <string>
using Dynos::CCall;

static int failed = 0;
// "F" Fn down, "f" up; "C" Command, "D" the right one; "x" another key goes down, "." it waits long enough.
static void check(const std::string& what, const std::string& does, const std::string& wanted) {
    CCall       call;
    std::string heard;
    bool        waiting = false;
    const auto  add = [&](const std::vector<CCall::eWord>& words) { for (const auto W : words) heard += W == CCall::CALL_DOWN ? "down " : W == CCall::CALL_UP ? "up " : "cancel "; };
    for (const char K : does) {
        bool waits = false;
        if (K == '.') {
            if (waiting) add(call.wait());
            waiting = false;
        } else
            add(call.key(K == 'F' || K == 'f' ? 464 : K == 'C' || K == 'c' ? 125 : K == 'D' || K == 'd' ? 126 : 105, K >= 'A' && K <= 'Z' ? true : K == 'x', waits));
        waiting |= waits;
    }
    failed += heard != wanted;
    std::cout << (heard == wanted ? "OK     " : "FAILED ") << what << (heard == wanted ? "" : ": " + heard + "instead of " + wanted) << "\n";
}

int main() {
    check("held, Fn first", "FC.cf", "down up ");
    check("held, Command first", "CF.fc", "down up ");
    check("the right Command", "FD.fd", "down up ");
    check("a tap", "FCcf.", "down up ");
    check("Fn Command Left is a shortcut", "FCx.cf", "");
    check("also when it comes late", "FC.xcf", "down cancel ");
    check("Command alone", "C.c", "");
    check("Fn alone", "F.f", "");
    check("Command C, then Fn", "CxF.fc", "");
    check("twice in a row", "FC.cfFC.cf", "down up down up ");
    check("Fn stays down for a second call", "FC.cC.cf", "down up ");
    check("a shortcut, then a call", "FCxcfFC.cf", "down up ");
    std::cout << (failed ? "Some tests failed.\n" : "All passed.\n");
    return failed != 0;
}
