// Opens a window with every kind of widget, with our plug-in as the session loads it. look-test [folder for the pictures]
#include "look.hpp"

#include <QtWidgets>
#include <cstdio>
#include <functional>

static int  failed = 0;
static void ok(const char* what, bool good) { failed += !good; std::printf("%s %s\n", good ? "OK    " : "FAILED", what); }
static int  complaints = 0;

static QWidget* gallery() {
    auto* window = new QMainWindow;
    window->setWindowTitle("Look");
    for (const auto* name : {"File", "Edit", "View"})
        window->menuBar()->addMenu(name)->addAction("Open…", QKeySequence::Open, [] {});
    auto* tools = window->addToolBar("Tools");
    for (const auto icon : {QStyle::SP_FileIcon, QStyle::SP_DirIcon, QStyle::SP_DialogSaveButton})
        tools->addAction(window->style()->standardIcon(icon), "Tool");
    auto* tabs = new QTabWidget;
    auto* page = new QWidget;
    auto* grid = new QGridLayout(page);
    auto* main = new QPushButton("Default");
    auto* off  = new QPushButton("Disabled");
    auto* list = new QComboBox;
    auto* open = new QComboBox;
    auto* yes = new QCheckBox("Checked"), *no = new QCheckBox("Not checked"), *half = new QCheckBox("Partly");
    auto* one = new QRadioButton("One"), *two = new QRadioButton("Two");
    auto* slide = new QSlider(Qt::Horizontal);
    auto* bar   = new QProgressBar;
    auto* tree  = new QTreeWidget;
    auto* group = new QGroupBox("Group");
    main->setDefault(true), off->setEnabled(false), list->addItems({"Newton", "Faraday"}), open->addItems({"Editable"}), open->setEditable(true), yes->setChecked(true), one->setChecked(true);
    half->setTristate(true), half->setCheckState(Qt::PartiallyChecked), slide->setValue(40), bar->setValue(60), tree->setHeaderLabels({"Name", "Size"});
    auto* top = new QTreeWidgetItem(tree, {"Folder", ""});
    new QTreeWidgetItem(top, {"apple.txt", "2 KB"}), new QTreeWidgetItem(top, {"moon.txt", "3 KB"});
    tree->expandAll(), tree->setCurrentItem(top->child(0));
    auto* inner = new QVBoxLayout(group);
    inner->addWidget(one), inner->addWidget(two);
    const QList<QWidget*> LEFT = {new QPushButton("Button"), main, off, list, open, new QLineEdit("A line of text"), new QSpinBox, yes, no, half};
    for (int i = 0; i < LEFT.size(); ++i)
        grid->addWidget(LEFT[i], i, 0);
    grid->addWidget(tree, 0, 1, 6, 1), grid->addWidget(group, 6, 1, 2, 1), grid->addWidget(slide, 8, 1), grid->addWidget(bar, 9, 1);
    tabs->addTab(page, "Controls"), tabs->addTab(new QPlainTextEdit("Text"), "Text"), tabs->addTab(new QWidget, "Empty");
    auto* middle = new QWidget;
    (new QVBoxLayout(middle))->addWidget(tabs);
    window->setCentralWidget(middle);
    window->statusBar()->showMessage("Ready");
    window->resize(620, 520);
    return window;
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_GENERIC_PLUGINS", "dynos-keys");
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& text) {
        if (text.contains("stylesheet", Qt::CaseInsensitive) || text.contains("style sheet", Qt::CaseInsensitive) || text.contains("pixmap"))
            ++complaints;
        std::fprintf(stderr, "%s\n", qPrintable(text));
    });
    QTemporaryDir state;
    QDir(state.path()).mkdir("dynos");
    const auto write = [&](bool dark, const char* accent) { // as the desktop does: a new file in the place of the old one
        QSaveFile file(state.filePath("dynos/look.json"));
        if (file.open(QIODevice::WriteOnly) && file.write(QString(R"({"dark":%1,"accent":"%2"})").arg(dark ? "true" : "false", accent).toUtf8()))
            file.commit();
    };
    qputenv("XDG_STATE_HOME", state.path().toUtf8());
    write(false, "#0a84ff");
    QApplication app(argc, argv);
    QApplication::setStyle("Fusion");
    auto*      window = gallery();
    const auto until  = [&](const std::function<bool()>& there) {
        window->show();
        for (QElapsedTimer clock = [] { QElapsedTimer c; c.start(); return c; }(); clock.elapsed() < 5000 && !there();)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return there();
    };
    const auto shoot = [&](const char* name) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        if (argc > 1)
            window->grab().save(QString(argv[1]) + "/qt-" + name + ".png");
    };
    const auto wears = [&](bool dark, const char* accent) { return app.styleSheet() == DynosLook::sheet(dark, QColor(accent)) && app.palette().color(QPalette::Base) == QColor(DynosLook::colours(dark).paper); };
    ok("the plug-in dresses the app in light", until([&] { return wears(false, "#0a84ff"); }));
    ok("the sheet is there, and every name is filled in", app.styleSheet().contains("QPushButton") && !app.styleSheet().contains('@'));
    shoot("light");
    write(true, "#0a84ff");
    ok("it turns dark while the app runs", until([&] { return wears(true, "#0a84ff"); }));
    shoot("dark");
    write(true, "#ff9f0a");
    ok("it takes another accent", until([&] { return wears(true, "#ff9f0a"); }));
    app.setStyleSheet("QLabel { color: red; }");
    write(false, "#0a84ff");
    until([clock = [] { QElapsedTimer c; c.start(); return c; }()] { return clock.elapsed() > 600; });
    ok("an app with a look of its own keeps it", app.styleSheet() == "QLabel { color: red; }");
    ok("Qt understands every line", complaints == 0);
    delete window;
    return failed;
}
