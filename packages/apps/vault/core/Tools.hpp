// Programs that do what we do not: they get their arguments as a list, never through a shell.
#pragma once
#include "Watch.hpp"
#include <QByteArray>
#include <QStringList>
#include <QTemporaryDir>

namespace Tools {
    struct Call {
        QString     tool;
        QStringList arguments;
        QByteArray  input = {};
        QString     into = {};                                 // a file that gets what it says
    };
    using Line = std::function<void(const QByteArray&)>;       // each line it says, for the progress

    // A file under a name that means nothing to anyone: "in.png" in a folder of our own. For programs that see more in
    // a name than a name, as ImageMagick does in "a[0].png" and "%d".
    class Alias {
      public:
        Alias(const QString& path, const QString& ending);
        QString path() const { return m_path; }
        QString beside(const QString& name) const { return m_dir.filePath(name); }

      private:
        QTemporaryDir m_dir;
        QString       m_path;
    };

    QString    path(const QString& tool);                      // empty: it is not installed
    QString    missing(const QStringList& tools);              // "ffmpeg is not installed."; empty if all are there
    QByteArray run(const Call& call, Watch& watch, const Line& line = {}, qint64 most = 1 << 20); // what it says; Trouble if it fails
}
