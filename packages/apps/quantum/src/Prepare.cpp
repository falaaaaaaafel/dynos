#include "Prepare.hpp"
#include "Term.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>

// The marks for the shells and the shaders lie beside the QML, wherever that is.
static QString folder() {
    const QStringList words = QCoreApplication::arguments();
    const auto        at    = words.indexOf("--qml");
    const QString     from  = at > 0 && at + 1 < words.size() ? words[at + 1] : QString("/usr/share/dynos/apps");
    return QDir(from).absoluteFilePath("quantum");
}

void prepare(QQmlEngine& engine, const Asked& asked) {
    qmlRegisterType<Term>("org.dynos.quantum", 1, 0, "Term");
    qmlRegisterUncreatableType<Session>("org.dynos.quantum", 1, 0, "Session", "host.open() makes them");
    Sheet::shaders = folder();
    auto* host     = new Host(asked, folder() + "/shell", &engine);
    engine.rootContext()->setContextProperty("host", host);
    if (asked.drop) {
        host->listen();
        QGuiApplication::setQuitOnLastWindowClosed(false);
    }
}
