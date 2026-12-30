// What a desktop gets that shows the menus of its apps itself. Such a desktop is played here by a platform theme: Qt hands
// it the same calls as it hands to D-Bus on Linux.
#include "Stage.hpp"

#include <private/qguiapplication_p.h>
#include <qpa/qplatformmenu.h>
#include <qpa/qplatformtheme.h>

struct Item : QPlatformMenuItem {
    QString        text;
    QPlatformMenu* menu = nullptr;
    QKeySequence   key;
    bool           line = false, checkable = false, checked = false, enabled = true;
    void setText(const QString& t) override { text = t; }
    void setMenu(QPlatformMenu* m) override { menu = m; }
    void setIsSeparator(bool l) override { line = l; }
    void setCheckable(bool c) override { checkable = c; }
    void setChecked(bool c) override { checked = c; }
    void setShortcut(const QKeySequence& k) override { key = k; }
    void setEnabled(bool e) override { enabled = e; }
    void setIcon(const QIcon&) override {}
    void setVisible(bool) override {}
    void setFont(const QFont&) override {}
    void setRole(MenuRole) override {}
    void setIconSize(int) override {}
};
// A list in which things are put before others.
template <class T> void put(QList<T*>& all, T* one, T* before) { all.removeAll(one); const auto at = all.indexOf(before); all.insert(at < 0 ? all.size() : at, one); }

struct Menu : QPlatformMenu {
    QString                  text;
    QList<QPlatformMenuItem*> items;
    void insertMenuItem(QPlatformMenuItem* i, QPlatformMenuItem* before) override { put(items, i, before); }
    void removeMenuItem(QPlatformMenuItem* i) override { items.removeAll(i); }
    void setText(const QString& t) override { text = t; }
    QPlatformMenuItem* menuItemAt(int i) const override { return items.value(i); }
    QPlatformMenuItem* menuItemForTag(quintptr) const override { return nullptr; }
    void syncMenuItem(QPlatformMenuItem*) override {}
    void syncSeparatorsCollapsible(bool) override {}
    void setIcon(const QIcon&) override {}
    void setEnabled(bool) override {}
    void setVisible(bool) override {}

    Item* find(const QString& name) const {
        for (auto* i : items)
            if (auto* item = static_cast<Item*>(i); item->text == name)
                return item;
        return nullptr;
    }
};
struct Bar : QPlatformMenuBar {
    static inline QList<Bar*> all;
    QList<QPlatformMenu*>     menus;
    Bar() { all << this; }
    ~Bar() override { all.removeAll(this); }
    void insertMenu(QPlatformMenu* m, QPlatformMenu* before) override { put(menus, m, before); }
    void removeMenu(QPlatformMenu* m) override { menus.removeAll(m); }
    void syncMenu(QPlatformMenu*) override {}
    void handleReparent(QWindow*) override {}
    QPlatformMenu* menuForTag(quintptr) const override { return nullptr; }

    Item* find(const QString& menu, const QString& name) const {
        for (auto* m : menus)
            if (static_cast<Menu*>(m)->text == menu)
                return static_cast<Menu*>(m)->find(name);
        return nullptr;
    }
};
struct Theme : QPlatformTheme {
    QPlatformMenuItem* createPlatformMenuItem() const override { return new Item; }
    QPlatformMenu*     createPlatformMenu() const override { return new Menu; }
    QPlatformMenuBar*  createPlatformMenuBar() const override { return new Bar; }
};

class MenubarTest : public QObject {
    Q_OBJECT
    Stage&  s;
    Ground& g;
    Theme   m_theme;
    QPlatformTheme* m_real = nullptr;

    void handOver(QQuickWindow* w) {                           // as if the desktop had said that it takes them
        for (auto* child : w->findChildren<QQuickItem*>())
            if (child->property("source").toString().endsWith("DesktopMenu.qml"))
                child->setProperty("active", true);
        QTest::qWait(60);
    }
    Item* entry(const QString& menu, const QString& name) { return Bar::all.last()->find(menu, name); }

  public:
    explicit MenubarTest(Stage& stage) : s(stage), g(stage.ground) {}

  private slots:
    void initTestCase() { m_real = std::exchange(QGuiApplicationPrivate::platform_theme, &m_theme); }
    void cleanupTestCase() { QGuiApplicationPrivate::platform_theme = m_real; }
    void cleanup() {
        s.stop();
        for (const auto* key : {"Ctrl+N", "Ctrl+2", "Ctrl+D"}) // none may stay behind
            QCOMPARE(QGuiApplicationPrivate::instance()->shortcutMap.removeShortcut(0, nullptr, QKeySequence(key)), 0);
        QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n')));
    }
    void menus() {
        s.open(s.set("a", {"a.txt", "b.txt"}), 2);
        handOver(s.window());
        QCOMPARE(Bar::all.size(), 1);
        QStringList titles;
        for (auto* m : Bar::all.first()->menus)
            titles << static_cast<Menu*>(m)->text;
        QCOMPARE(titles, (QStringList{"File", "Edit", "View", "Go", "Window", "Help"}));
        QVERIFY(entry("File", "New Folder") && entry("File", "New Folder")->enabled);
        QCOMPARE(entry("File", "New Folder")->key, QKeySequence("Ctrl+Shift+N"));
        QCOMPARE(entry("View", "Smaller Icons")->key, QKeySequence("Ctrl+-"));
        QCOMPARE(entry("Go", "Enclosing Folder")->key, QKeySequence("Ctrl+Up"));
        QCOMPARE(entry("File", "Move to Trash")->key, QKeySequence("Ctrl+Backspace"));
        QVERIFY(!entry("File", "Duplicate")->enabled);         // nothing is chosen
        QVERIFY(entry("View", "as Icons")->checked && !entry("View", "as List")->checked);
        s.type("a");
        QTRY_VERIFY(entry("File", "Duplicate")->enabled);
        emit entry("File", "Duplicate")->activated();
        s.settled();
        QCOMPARE(s.names("a"), (QStringList{"a copy.txt", "a.txt", "b.txt"}));
        QTRY_VERIFY(entry("Edit", "Undo Copy of “a.txt”") || entry("Edit", "Undo Duplicate of “a.txt”"));
        const auto* sorts = static_cast<Menu*>(entry("View", "Sort By")->menu);
        QVERIFY(sorts && sorts->find("Name")->checked);
        emit sorts->find("Size")->activated();
        QCOMPARE(s.ask("space.pane.list.sort").toString(), "size");
        QTRY_VERIFY(static_cast<Menu*>(entry("View", "Sort By")->menu)->find("Size")->checked);
    }
    void keysWorkOnce() {
        s.open(s.set("b", {"a.txt"}), 1);
        handOver(s.window());
        s.type("a");
        s.key(Qt::Key_D, cmd);                                 // the menu bar and the window both know this key
        s.settled();
        QCOMPARE(s.names("b"), (QStringList{"a copy.txt", "a.txt"}));
        QTRY_COMPARE(s.ask("space.pane.list.picks").toInt(), 1);
        s.key(Qt::Key_D, Qt::MetaModifier);
        s.settled();
        QCOMPARE(s.names("b").size(), 3);
        s.type("a.");
        s.key(Qt::Key_Return);
        s.key(Qt::Key_A, cmd);                                 // while a name is typed ⌘A belongs to the name
        s.type("new.md");
        s.key(Qt::Key_Return);
        s.settled();
        QVERIFY(g.there("b/new.md") && !g.there("b/a.txt"));
    }
    void notBehindASheetOrAName() {
        s.open(s.set("d", {"a.txt"}), 1);
        handOver(s.window());
        s.type("a");
        s.key(Qt::Key_Return);
        s.type("b");
        s.key(Qt::Key_D, cmd);                                 // a name is being typed
        s.key(Qt::Key_Backspace, cmd);
        QCOMPARE(s.window()->activeFocusItem()->property("text").toString(), ".txt"); // the letters went, not the file
        s.key(Qt::Key_Backspace, Qt::MetaModifier);
        QTest::qWait(200);
        QCOMPARE(s.names("d"), QStringList{"a.txt"});
        s.key(Qt::Key_Escape);
        s.key(Qt::Key_Backspace, cmd | option);                // for good? A question
        QTest::qWait(200);
        QVERIFY(s.ask("space.asks").toBool());
        s.key(Qt::Key_D, cmd);
        emit entry("File", "Move to Trash")->activated();
        s.settled();
        QCOMPARE(s.names("d"), QStringList{"a.txt"});
        s.key(Qt::Key_Escape);
    }
    void eachWindowItsOwn() {
        s.open(s.set("c", {"a.txt"}), 1);
        handOver(s.window());
        s.key(Qt::Key_N, cmd);
        QCOMPARE(s.windows().size(), 2);
        auto* second = s.windows().last();
        handOver(second);
        QCOMPARE(Bar::all.size(), 2);
        second->requestActivate();
        QTRY_VERIFY(second->isActive());
        QTest::keyClick(second, Qt::Key_2, cmd);               // two bars know this key; the one of this window counts
        QCOMPARE(s.ask("space.pane.view", second).toString(), "list");
        QCOMPARE(s.ask("space.pane.view").toString(), "icons");
        second->close();
        QTRY_COMPARE(Bar::all.size(), 1);
    }
};

int main(int argc, char** argv) { return onStage<MenubarTest>(argc, argv); }
#include "menubar_test.moc"
