// Which shaders are made before they are needed (Kinds.hpp).
#include "Kinds.hpp"

#include <cstdio>

using namespace Dynos;

static int bad = 0;
static void ok(bool is, const char* what) {
    printf("%s %s\n", is ? "OK    " : "FAILED", what);
    bad += !is;
}

int main() {
    const SKind A{10, 9, 9, 9}, B{10, 32777, 9, 9}, C{3, 14, 1, 9};
    CKinds      kinds("0.57.2 37", {A, B});
    ok(kinds.met(A).empty() && kinds.met(B).empty(), "what is known is not remembered twice");
    const auto LINE = kinds.met(C);
    ok(LINE == "3 14 1 9\n" && kinds.met(C).empty() && kinds.all().size() == 3, "a new kind is one line, once");

    CKinds next("0.57.2 37", {A, B});
    ok(next.read("0.57.2 37\n" + LINE + "10 9 9 9\nnonsense\n7 1\n") && next.all() == std::vector<SKind>{A, B, C}, "the next time it is there, after the usual ones, and what is not a kind is left out");

    CKinds other("0.58.0 38", {A});
    ok(!other.read("0.57.2 37\n" + LINE) && other.all().size() == 1, "the numbers of another version are not used");
    ok(!CKinds("1", {}).read(""), "an empty file is no list");

    CKinds      many("1", {});
    std::string text = "1\n";
    for (int i = 0; i < 500; ++i)
        text += std::to_string(i) + " 0 0 0\n";
    ok(many.read(text) && many.all().size() == CKinds::MOST && many.met({900, 0, 0, 0}).empty(), "the list has an end");
    return bad;
}
