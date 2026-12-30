// What was opened lately: with Vault, and with the apps that keep the desktop's list (recently-used.xbel).
#pragma once
#include <QStringList>

namespace Recent {
    QStringList all(int most = 100);                           // paths, the newest first
    void        add(const QStringList& paths);
}
