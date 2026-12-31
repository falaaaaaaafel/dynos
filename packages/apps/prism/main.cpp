#include "../common/Desk.hpp"
#include "model/Prism.hpp"
#include "model/Types.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <cstdlib>

int main(int argc, char** argv) {
    return Dynos::run(argc, argv, "Prism", [](QQmlApplicationEngine& engine, Desk&) {
        Types::add();
        const auto given = Bus::absolute(engine.rootContext()->contextProperty("given").toStringList());
        // One Prism has all windows: it holds what is copied between them, and the memory of what it drew.
        if (Bus::handedOver(given))
            std::_Exit(0);                                     // nothing was begun, so there is nothing to put away
        auto* prism = new Prism({}, keyOfTheKeyring, Printers::cups(), &engine);
        engine.rootContext()->setContextProperty("prism", prism);
        engine.rootContext()->setContextProperty("given", given);
        engine.addImageProvider("prism", new Small);
        Bus::serve(*prism);
        QGuiApplication::setQuitOnLastWindowClosed(false);     // Main.qml says when it is over
    });
}
