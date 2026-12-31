#include "../common/Desk.hpp"
#include "Bus.hpp"
#include "Types.hpp"
#ifdef HAVE_MPV
#include "Mpv.hpp"
#else
#include "Pretend.hpp"
#endif

#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>

int main(int argc, char** argv) {
    // `--record film|sound|screen` and `--stop` are for shortcuts and for the menu of the icon.
    QStringList wishes;
    QString     folder = "/usr/share/dynos/apps";
    int         rest   = 1;
    for (int i = 1; i < argc; ++i) {
        const auto word = QString::fromLocal8Bit(argv[i]);
        if (word == "--record" && i + 1 < argc)
            wishes << word << QString::fromLocal8Bit(argv[++i]);
        else if (word == "--stop")
            wishes << word;
        else {
            if (word == "--qml" && i + 1 < argc)
                folder = QString::fromLocal8Bit(argv[i + 1]);
            argv[rest++] = argv[i];
        }
    }
    argc = rest;
    argv[argc] = nullptr;
#ifdef HAVE_MPV
    Engine::maker = [](QObject* parent) -> Engine* { return new Mpv(parent); };
#else
    Engine::maker = [](QObject* parent) -> Engine* { return new Pretend(parent); };
#endif
    Types::beforeQt();
    return Dynos::run(argc, argv, "Photon", [&](QQmlApplicationEngine& engine, Desk&) {
        const auto orders = Bus::orders(wishes + engine.rootContext()->contextProperty("given").toStringList());
        auto*      photon = Types::add(engine, QDir(folder).absoluteFilePath("photon"));
        engine.rootContext()->setContextProperty("orders", QVariantMap{{"open", orders.open}, {"record", orders.record}});
        // The last window may close while a film is still on its way out: Main.qml says when it is over.
        QGuiApplication::setQuitOnLastWindowClosed(false);
        photon->leaves = orders.stop || Bus::handedOver(orders);
        if (photon->leaves)
            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
        else
            Bus::serve(*photon);
        if (orders.stop)                                       // if there is one, it has been told
            Bus::handedOver(orders);
    });
}
