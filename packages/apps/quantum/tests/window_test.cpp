// The whole program without a display: WindowTest.qml uses it, with real shells. Any warning of QML is a mistake.
#include "../../common/Desk.hpp"
#include "../../common/Menus.hpp"
#include "../src/Prepare.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSettings>
#include <QTemporaryDir>
#include <iostream>

class Opened : public QObject {            // what would go to other programs
    Q_OBJECT
  public:
    QStringList      files;
    Q_INVOKABLE void file(const QUrl& url) { files << url.toLocalFile(); }
};

int main(int, char** argv) {
    const QDir    apps = QFileInfo(QString(QUANTUM_SOURCE) + "/app.cmake").canonicalFilePath().section('/', 0, -3);
    const QString kit  = DYNOS_SHELL;
    if (kit.isEmpty())
        return std::cout << "The shell of dynOS is not here: not tested" << std::endl, 77;
    QTemporaryDir stage;                  // the folders as they are once all is installed
    QDir(stage.path()).mkpath("apps");
    QDir(stage.path()).mkpath("tests");
    QDir(stage.path()).mkpath("home");
    QFile::link(kit, stage.filePath("shell"));
    QFile::link(apps.filePath("quantum/qml"), stage.filePath("apps/quantum"));
    QFile::link(apps.filePath("sigma/qml"), stage.filePath("apps/sigma"));
    QFile::copy(apps.filePath("quantum/tests/WindowTest.qml"), stage.filePath("tests/WindowTest.qml"));
    for (const auto& [name, value] : {std::pair{"QT_QPA_PLATFORM", QByteArray("offscreen")}, {"QT_QUICK_BACKEND", "software"}, {"SHELL", "/bin/sh"}, {"PS1", "$ "}, {"HOME", stage.filePath("home").toUtf8()}})
        qputenv(name, value);

    QByteArray      place = stage.filePath("apps").toUtf8(), option = "--qml";
    char*           words[] = {argv[0], option.data(), place.data(), nullptr};
    int             count   = 3;
    QGuiApplication app(count, words);
    QGuiApplication::setQuitOnLastWindowClosed(false);
    QCoreApplication::setOrganizationName("dynos-test");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, stage.filePath("home"));

    Opened opened;
    QDesktopServices::setUrlHandler("file", &opened, "file");

    Desk        desk(stage.filePath("look.json"));
    QStringList wrong;
    QQmlEngine  engine;
    QObject::connect(&engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& all) { for (const auto& e : all) wrong << e.toString(); });
    engine.rootContext()->setContextProperty("desk", &desk);
    prepare(engine, Asked{});
    QQmlComponent                  component(&engine, QUrl::fromLocalFile(stage.filePath("tests/WindowTest.qml")));
    const std::unique_ptr<QObject> test(component.create());
    if (!test)
        return std::cout << component.errorString().toStdString() << std::endl, 1;
    QElapsedTimer clock;
    clock.start();
    while (!test->property("done").toBool() && clock.elapsed() < 90000)
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
    wrong += test->property("wrong").toStringList();
    if (opened.files != QStringList{"/odd #1?/a b.txt"})
        wrong << "a file that was clicked: " + opened.files.join(", ");
    // What the desktop shows in its island, and what comes back from there
    const auto menus = [&] { return desk.menus() ? desk.menus()->All() : QString(); };
    if (const QString all = menus(); !all.contains("\"New Tab\"") || !all.contains("\"⌘D\""))
        wrong << "the menus for the desktop: " + all.left(200);
    else {
        const auto tabs = all.count("\"id\":\"show\"");
        desk.menus()->Choose("tab", "[]");
        for (clock.restart(); menus().count("\"id\":\"show\"") <= tabs && clock.elapsed() < 3000;)
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
        if (menus().count("\"id\":\"show\"") <= tabs)
            wrong << "a menu item that the desktop chooses does nothing";
    }
    for (const QString& w : std::as_const(wrong))
        std::cout << "FAILED " << w.toStdString() << std::endl;
    std::cout << test->property("count").toInt() << " looked at, " << wrong.size() << " failed" << std::endl;
    return !wrong.isEmpty() || !test->property("done").toBool();
}
#include "window_test.moc"
