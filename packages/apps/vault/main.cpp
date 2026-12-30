#include "../common/Desk.hpp"
#include "model/Bus.hpp"
#include "model/Thumbs.hpp"
#include "model/Vault.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>

int main(int argc, char** argv) {
    // D-Bus starts us with --service: somebody wants something, and says what a moment later.
    const auto end     = std::remove_if(argv + 1, argv + argc, [](const char* a) { return qstrcmp(a, "--service") == 0; });
    const bool service = end != argv + argc;
    argc               = int(end - argv);
    return Dynos::run(argc, argv, "Vault", [service](QQmlApplicationEngine& engine, Desk&) {
        const auto given = engine.rootContext()->contextProperty("given").toStringList();
        const bool other = Bus::handedOver(given, service);
        auto*      vault = new Vault(&engine);
        vault->quiet     = service || other;
        if (other)
            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
        else {
            if (const auto run = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation); !run.isEmpty())
                vault->jobs()->keepIn(run + "/dynos-vault-deeds");
            Bus::serve(*vault);
        }
        // The last window may close while something is still being copied: Main.qml says when it is over.
        QGuiApplication::setQuitOnLastWindowClosed(false);
        engine.addImageProvider("file", new Thumbs);
        engine.rootContext()->setContextProperty("vault", vault);
        engine.rootContext()->setContextProperty("given", Bus::absolute(given));
    });
}
