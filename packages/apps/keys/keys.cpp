// The keys of a Mac in the shortcuts that Qt apps show. Qt asks its translators for the names, so this plug-in, which the
// session loads into every Qt app (QT_QPA_GENERIC_PLUGINS=dynos-keys), brings one. What an app stores stays "Ctrl+S".
#include <QCoreApplication>
#include <QGenericPlugin>
#include <QHash>
#include <QTranslator>

namespace {
    class Keys final : public QTranslator {
      public:
        using QTranslator::QTranslator;
        bool    isEmpty() const override { return false; }
        QString translate(const char* context, const char* text, const char*, int) const override {
            static const QHash<QByteArray, QString> NAMES = {
                {"Ctrl", QStringLiteral("⌘")}, {"Shift", QStringLiteral("⇧")}, {"Alt", QStringLiteral("⌥")}, {"Meta", QStringLiteral("⌃")}, {"+", QStringLiteral("")}, {"Return", QStringLiteral("↩")}, {"Enter", QStringLiteral("⌤")},
                {"Esc", QStringLiteral("esc")}, {"Backspace", QStringLiteral("⌫")}, {"Del", QStringLiteral("⌦")}, {"Delete", QStringLiteral("⌦")}, {"Tab", QStringLiteral("⇥")}, {"Backtab", QStringLiteral("⇤")}, {"Left", QStringLiteral("←")},
                {"Right", QStringLiteral("→")}, {"Up", QStringLiteral("↑")}, {"Down", QStringLiteral("↓")}, {"PgUp", QStringLiteral("⇞")}, {"PgDown", QStringLiteral("⇟")}, {"Home", QStringLiteral("↖")}, {"End", QStringLiteral("↘")},
            };
            return context && qstrcmp(context, "QShortcut") == 0 ? NAMES.value(text) : QString(); // null: ask the next one
        }
    };
}

class KeysPlugin final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "keys.json")

  public:
    QObject* create(const QString& key, const QString&) override {
        if (key.compare(u"dynos-keys", Qt::CaseInsensitive) != 0 || !qApp)
            return nullptr;
        auto* keys = new Keys; // without a parent: Qt deletes the objects of its plug-ins itself
        QCoreApplication::installTranslator(keys);
        return keys;
    }
};

#include "keys.moc"
