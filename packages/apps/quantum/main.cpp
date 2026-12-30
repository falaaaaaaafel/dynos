#include "../common/Desk.hpp"
#include "src/Prepare.hpp"

#include <QQmlApplicationEngine>
#include <iostream>

static constexpr const char* HELP = R"(dynos-quantum [options] [-e COMMAND ARGUMENTS...]
  -e COMMAND ...             run this instead of the shell; takes all that follows
  --working-directory DIR    begin in this folder
  --title TITLE              name of the first tab
  --class NAME               accepted, and without effect
  --drop                     show or hide the window that drops from the top of the screen
)";

int main(int argc, char** argv) {
    const Asked asked = Asked::from(argc, argv);
    if (asked.help || !asked.wrong.isEmpty()) {
        (asked.help ? std::cout : std::cerr) << (asked.help ? HELP : qPrintable(asked.wrong + "\n"));
        return asked.help ? 0 : 2;
    }
    if (asked.drop && Host::call("drop"))
        return 0;                         // the one that runs has it
    std::vector<QByteArray> words;
    std::vector<char*>      rest;
    for (const QString& word : asked.rest)
        words.push_back(word.toLocal8Bit());
    for (QByteArray& word : words)
        rest.push_back(word.data());
    const int count = int(rest.size());
    rest.push_back(nullptr);
    return Dynos::run(count, rest.data(), "Quantum", [&](QQmlApplicationEngine& engine, Desk&) { prepare(engine, asked); });
}
