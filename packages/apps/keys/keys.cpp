// The keys of a Mac in the shortcuts that Qt apps show. Qt asks its translators for the names, so this plug-in, which the
// session loads into every Qt app (QT_QPA_GENERIC_PLUGINS=dynos-keys), brings one. What an app stores stays "Ctrl+S". It says
// "⌘+⇧+S", with a sign behind ⌘ that is not seen: the fonts then know that this was Ctrl and draw ⇧⌘S, but ⌃H for Ctrl+H (sign-keys).
// It also tells every Qt app whether it is light or dark, and gives apps made of widgets the look of dynOS (look/).
#include "look/look.hpp"

#include <QDir>
#include <QFileSystemWatcher>
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QStyleHints>
#include <QTranslator>
#include <utility>

namespace {
    class Keys final : public QTranslator {
      public:
        Keys() {
            // Later, because its app is still being made.
            QMetaObject::invokeMethod(this, [this] {
                if (!qApp || qEnvironmentVariableIsSet("DYNOS_PLAIN"))
                    return;
                connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this] { read(); });
                connect(&m_watch, &QFileSystemWatcher::fileChanged, this, [this] { read(); });
                m_watch.addPath(QFileInfo(m_file).path()); // the folder too: a file that is replaced is no longer watched
                read();
            }, Qt::QueuedConnection);
        }

        bool    isEmpty() const override { return false; }
        QString translate(const char* context, const char* text, const char*, int) const override {
            static const QHash<QByteArray, QString> NAMES = {
                {"Ctrl", QStringLiteral("⌘\u2064")}, {"Shift", QStringLiteral("⇧")}, {"Alt", QStringLiteral("⌥")}, {"Meta", QStringLiteral("⌃")}, {"Return", QStringLiteral("↩")}, {"Enter", QStringLiteral("⌤")},
                {"Esc", QStringLiteral("esc")}, {"Backspace", QStringLiteral("⌫")}, {"Del", QStringLiteral("⌦")}, {"Delete", QStringLiteral("⌦")}, {"Tab", QStringLiteral("⇥")}, {"Backtab", QStringLiteral("⇤")}, {"Left", QStringLiteral("←")},
                {"Right", QStringLiteral("→")}, {"Up", QStringLiteral("↑")}, {"Down", QStringLiteral("↓")}, {"PgUp", QStringLiteral("⇞")}, {"PgDown", QStringLiteral("⇟")}, {"Home", QStringLiteral("↖")}, {"End", QStringLiteral("↘")},
            };
            return context && qstrcmp(context, "QShortcut") == 0 ? NAMES.value(text) : QString(); // null: ask the next one
        }

      private:
        const QString      m_file = qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + QStringLiteral("/.local/state")) + QStringLiteral("/dynos/look.json");
        QFileSystemWatcher m_watch;
        QString            m_sheet, m_known;

        void read() { // what the desktop wrote (shell/desktop/Settings.qml)
            if (!m_watch.files().contains(m_file) && QFile::exists(m_file))
                m_watch.addPath(m_file);
            QFile file(m_file);
            if (!file.open(QIODevice::ReadOnly))
                return;
            const auto   ALL = QJsonDocument::fromJson(file.readAll()); // half a file reads as nothing
            const QColor ACCENT(ALL[u"accent"].toString());
            if (!ALL[u"dark"].isBool() || !ACCENT.isValid())
                return;
            const bool DARK = ALL[u"dark"].toBool();
            if (const auto NOW = ACCENT.name() + (DARK ? u'd' : u'l'); std::exchange(m_known, NOW) == NOW)
                return;
            QGuiApplication::styleHints()->setColorScheme(DARK ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
            // Apps made of widgets. The style sheet is a property here, so that the others need not load the widgets.
            if (!qApp->inherits("QApplication") || qApp->property("styleSheet").toString() != m_sheet) // or the app has a look of its own
                return;
            QGuiApplication::setPalette(DynosLook::palette(DARK, ACCENT));
            m_sheet = DynosLook::sheet(DARK, ACCENT);
            qApp->setProperty("styleSheet", m_sheet);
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
