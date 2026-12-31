#include "Safe.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
    QString why(int code) {
        switch (code) {
            case EACCES: case EPERM: return "You don’t have permission to save here.";
            case ENOSPC: case EDQUOT: return "The disk is full.";
            case EROFS: return "This disk is read-only.";
            case ENOENT: return "The folder no longer exists.";
            default: return QString::fromLocal8Bit(std::strerror(code)) + '.';
        }
    }
}

void Safe::write(const QString& given, const std::function<void(const QString&)>& make) {
    const QFileInfo info(given);
    const QString   path = info.isSymLink() && info.exists() ? info.canonicalFilePath() : given;
    const QFileInfo at(path);
    QString         ending = at.suffix();                      // some writers go by it
    const QString   part   = at.path() + QStringLiteral("/.%1-%2%3").arg(QString::number(QCoreApplication::applicationPid()), QString::number(QRandomGenerator::global()->generate(), 36), ending.isEmpty() ? ending : '.' + ending);
    struct Rest { QString path; ~Rest() { if (!path.isEmpty()) QFile::remove(path); } } rest{part};
    // Nobody else may read it before it has the permissions of the old one.
    const int fd = ::open(QFile::encodeName(part), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600);
    if (fd < 0)
        throw Trouble(why(errno));
    ::close(fd);
    make(part);
    struct stat was {};
    const bool  there = ::stat(QFile::encodeName(path), &was) == 0;
    const mode_t mask = ::umask(0);
    ::umask(mask);
    ::chmod(QFile::encodeName(part), there ? was.st_mode & 0777 : 0666 & ~mask);
    const int again = ::open(QFile::encodeName(part), O_RDONLY | O_CLOEXEC);
    if (again < 0)
        throw Trouble(why(errno));
    const bool safe = ::fsync(again) == 0 || errno == EINVAL;
    const int  code = errno;
    ::close(again);
    if (!safe)
        throw Trouble(why(code));
    if (::rename(QFile::encodeName(part), QFile::encodeName(path)) != 0)
        throw Trouble(why(errno));
    rest.path.clear();
}
void Safe::write(const QString& path, const QByteArray& bytes) {
    write(path, [&](const QString& part) {
        QFile f(part);
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.flush())
            throw Trouble(f.error() == QFileDevice::ResourceError ? QStringLiteral("The disk is full.") : f.errorString() + '.');
    });
}

QByteArray Safe::read(const QString& path, qint64 most) {
    QFile f(path);
    if (!f.exists())
        throw Trouble("The file no longer exists.");
    if (!f.open(QIODevice::ReadOnly))
        throw Trouble("The file could not be read: " + f.errorString() + '.');
    if (f.size() > most)
        throw Trouble("The file is too large.");
    return f.readAll();
}

QString Safe::free(const QString& path) {
    if (!QFileInfo::exists(path) && !QFileInfo(path).isSymLink())
        return path;
    const QFileInfo is(path);
    const QString   end = is.suffix().isEmpty() ? QString() : '.' + is.suffix(), base = is.path() + '/' + is.fileName().chopped(end.size());
    for (int i = 2;; ++i)
        if (const auto name = base + ' ' + QString::number(i) + end; !QFileInfo::exists(name) && !QFileInfo(name).isSymLink())
            return name;
}

Safe::Stamp Safe::stamp(const QString& path) {
    struct stat s {};
    if (::stat(QFile::encodeName(path), &s) != 0)
        return {};
#ifdef __APPLE__
    const auto t = s.st_mtimespec;
#else
    const auto t = s.st_mtim;
#endif
    return {qint64(s.st_size), qint64(t.tv_sec) * 1000000000 + t.tv_nsec, quint64(s.st_ino)};
}
