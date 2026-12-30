// Titles of windows with the names of dynOS: Names.hpp.   c++ -std=c++2c -I../dynos names-test.cpp -o names-test && ./names-test
#include "Names.hpp"

#include <cstdio>

using namespace Dynos;
static int  failed = 0;
static void say(const char* what, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", what);
    failed += !good;
}

int main() {
    const auto NAMES = namesOf("shotwell\tShotwell\tSpectra\nLollypop\tLollypop\tResonance\n\nbroken\n\tx\ty\na\t\tb\nmaps\tMaps\tMeridian\nend\tOld\t\n");
    say("lines that are no names are left out", NAMES.size() == 3 && NAMES[1].id == "lollypop");
    say("the whole title", named(NAMES, "org.gnome.Shotwell", "Shotwell") == "Spectra" && named(NAMES, "shotwell", "Shotwell") == "Spectra");
    say("after a dash of any length", named(NAMES, "org.gnome.Maps", "Bandung - Maps") == "Bandung - Meridian" && named(NAMES, "org.gnome.Maps", "Bandung – Maps") == "Bandung – Meridian" &&
            named(NAMES, "org.gnome.Maps", "Bandung — Maps") == "Bandung — Meridian");
    say("before a dash", named(NAMES, "org.gnome.Lollypop", "Lollypop - Albums") == "Resonance - Albums");
    say("a photo that is called like the app keeps its name", named(NAMES, "shotwell", "Shotwell harbour.jpg") == "Shotwell harbour.jpg" && named(NAMES, "org.gnome.Maps", "Old Maps") == "Old Maps");
    say("other apps are left alone", named(NAMES, "firefox", "Maps") == "Maps" && named(NAMES, "", "Shotwell") == "Shotwell" && named({}, "shotwell", "Shotwell") == "Shotwell");
    say("an empty title stays empty", named(NAMES, "shotwell", "").empty());
    return failed > 0;
}
