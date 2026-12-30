// Runs logic.js beside the scripts of the window, in the folders that they have once they are installed.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <iostream>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir    apps;
    const QDir       here(QUANTUM_SOURCE);
    QDir(apps.path()).mkdir("quantum");
    QFile::link(here.absoluteFilePath("../sigma/qml"), apps.filePath("sigma"));
    for (const QString& file : QDir(here.filePath("qml")).entryList({"*.js"}))
        QFile::copy(here.filePath("qml/" + file), apps.filePath("quantum/" + file));
    QFile::copy(here.filePath("tests/logic.js"), apps.filePath("quantum/logic.js"));

    QQmlEngine    engine;
    QQmlComponent component(&engine);
    component.setData("import QtQml\nimport 'logic.js' as Logic\nQtObject { property var result: Logic.run() }", QUrl::fromLocalFile(apps.filePath("quantum/Run.qml")));
    const std::unique_ptr<QObject> run(component.create());
    const QVariantMap              result = run ? run->property("result").toMap() : QVariantMap{{"wrong", QStringList(component.errorString())}};
    const QStringList              wrong  = result["wrong"].toStringList();
    for (const QString& w : wrong)
        std::cout << "FAILED " << w.toStdString() << std::endl;
    std::cout << result["count"].toInt() - wrong.size() << " passed, " << wrong.size() << " failed" << std::endl;
    return !wrong.isEmpty() || result["count"].toInt() == 0;
}
