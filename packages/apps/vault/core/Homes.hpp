// The folders that the desktop has agreed on (XDG base directories), the same on every system, so tests can move them.
#pragma once
#include <QDir>
#include <QString>

namespace Homes {
    inline QString of(const char* variable, const char* otherwise) {
        const auto set = qEnvironmentVariable(variable);
        return set.startsWith('/') ? QDir::cleanPath(set) : QDir::homePath() + otherwise;
    }
    inline QString data() { return of("XDG_DATA_HOME", "/.local/share"); }
    inline QString cache() { return of("XDG_CACHE_HOME", "/.cache"); }
    inline QString config() { return of("XDG_CONFIG_HOME", "/.config"); }
    inline QStringList dataFolders() {                         // our own first, then those of the system
        auto all = qEnvironmentVariable("XDG_DATA_DIRS", "/usr/local/share:/usr/share").split(':', Qt::SkipEmptyParts);
        all.prepend(data());
        return all;
    }
}
