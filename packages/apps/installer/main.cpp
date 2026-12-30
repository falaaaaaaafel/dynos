#include "../common/Desk.hpp"
#include "Setup.hpp"

#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char** argv) {
    return Dynos::run(argc, argv, "Installer", [](QQmlApplicationEngine& engine, Desk&) {
        engine.rootContext()->setContextProperty("setup", new Setup(&engine));
    });
}
