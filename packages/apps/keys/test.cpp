// Loads the plug-in as an app would, and reads what Qt then calls the shortcuts.
#include <QGuiApplication>
#include <QKeySequence>
#include <cstdio>

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QPA_GENERIC_PLUGINS", "dynos-keys");
    QGuiApplication app(argc, argv);
    int             failed = 0;
    const auto      is     = [&](const QKeySequence& keys, const QString& wanted, const QString& stored) {
        const auto shown = keys.toString(QKeySequence::NativeText), kept = keys.toString(QKeySequence::PortableText);
        const bool good  = shown == wanted && kept == stored && QKeySequence::fromString(kept) == keys;
        failed += !good;
        std::printf("%s %s, stored as %s\n", good ? "OK    " : "FAILED", qPrintable(shown), qPrintable(kept));
    };
    is(QKeySequence(Qt::CTRL | Qt::Key_S), QStringLiteral("⌘\u2064+S"), QStringLiteral("Ctrl+S"));
    is(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), QStringLiteral("⌘\u2064+⇧+Z"), QStringLiteral("Ctrl+Shift+Z"));
    is(QKeySequence(Qt::ALT | Qt::Key_Left), QStringLiteral("⌥+←"), QStringLiteral("Alt+Left"));
    is(QKeySequence(Qt::META | Qt::Key_F5), QStringLiteral("⌃+F5"), QStringLiteral("Meta+F5"));
    is(QKeySequence(Qt::CTRL | Qt::Key_Plus), QStringLiteral("⌘\u2064++"), QStringLiteral("Ctrl++"));
    return failed;
}
