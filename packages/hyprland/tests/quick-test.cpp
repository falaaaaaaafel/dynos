// The processor is asked to be quick and gets back what it had, whatever happens in between.
#include "Quick.hpp"
#include <fstream>
#include <iostream>
using Dynos::CQuick;
namespace fs = std::filesystem;

static int  failed = 0;
static void check(const std::string& what, const std::string& is, const std::string& wanted) {
    failed += is != wanted;
    std::cout << (is == wanted ? "OK     " : "FAILED ") << what << (is == wanted ? "" : ": " + is + " instead of " + wanted) << "\n";
}

int main() {
    char       place[] = "/tmp/quick-test-XXXXXX";
    const auto CPUS    = fs::path(mkdtemp(place));
    const auto FILE    = [&](int cpu) { return CPUS / ("cpu" + std::to_string(cpu)) / "cpufreq/energy_performance_preference"; };
    const auto SAY = [&](int cpu, const std::string& what) { std::ofstream(FILE(cpu)) << what << "\n"; };
    const auto SET = [&](const std::string& what) { for (int i = 0; i < 4; ++i) SAY(i, what); };
    const auto GET = [&](int cpu) {
        std::string word;
        std::ifstream(FILE(cpu)) >> word;
        return word;
    };
    for (int i = 0; i < 4; ++i)
        fs::create_directories(FILE(i).parent_path());
    fs::create_directories(CPUS / "cpuidle"); // also there, and not a processor

    // In sysfs a write is the whole of what is there; in these files the end of a longer word stays, so the test writes "60" once more.
    SET("balance_power");
    {
        CQuick quick(CPUS);
        check("asked to save: may be quick", quick.begin() ? "yes" : "no", "yes");
        check("all processors are asked", GET(0).substr(0, 2) + GET(3).substr(0, 2), "6060");
        SET("60");
        check("again while it lasts", quick.begin() ? "yes" : "no", "yes");
        SAY(2, "power");
        quick.end();
        check("what was there is back", GET(0) + " " + GET(3), "balance_power balance_power");
        check("what somebody else said stays", GET(2), "power");
        SET("power");
        check("who wants to save is not asked", quick.begin() ? "yes" : "no", "no");
        SET("performance");
        check("nor who is quick already", quick.begin() ? "yes" : "no", "no");
        SET("balance_performance");
        quick.begin();
        SET("60");
    }
    check("the end of the compositor is an end too", GET(1), "balance_performance");
    SET("60");
    { CQuick quick(CPUS); }
    check("after a crash it saves again", GET(1), "balance_power");
    for (int i = 0; i < 4; ++i)
        fs::remove(FILE(i));
    check("where it may not be asked nothing happens", CQuick(CPUS).begin() ? "yes" : "no", "no");
    fs::remove_all(CPUS);

    const auto MEANS = [](uint32_t code, bool held = false, bool panel = false) { return CQuick::means(code, held, panel) ? "yes" : "no"; };
    for (const auto& [name, code] : {std::pair{"a letter", KEY_G}, {"a digit", KEY_7}, {"space", KEY_SPACE}, {"backspace", KEY_BACKSPACE}, {"shift", KEY_LEFTSHIFT}, {"an arrow", KEY_LEFT}, {"a comma", KEY_COMMA}})
        check(std::string("who writes needs nothing: ") + name, MEANS(code), "no");
    for (const auto& [name, code] : {std::pair{"Command", KEY_LEFTMETA}, {"Control", KEY_LEFTCTRL}, {"Option", KEY_LEFTALT}, {"Escape", KEY_ESC}, {"Return", KEY_ENTER}, {"Tab", KEY_TAB}, {"F3", KEY_F3}, {"louder", KEY_VOLUMEUP}})
        check(std::string("something appears: ") + name, MEANS(code), "yes");
    check("a shortcut", MEANS(KEY_G, true), "yes");
    check("a letter typed into a panel", MEANS(KEY_G, false, true), "yes");
    return failed != 0;
}
