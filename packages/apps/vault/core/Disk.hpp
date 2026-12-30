// What dynOS and the Mac, on which this is tested, ask of their kernels in different words. Only Files.cpp and Entry.cpp need it.
#pragma once
#include <QByteArray>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/fs.h>
#include <sys/ioctl.h>
#endif

namespace Disk {
#ifdef __linux__
    inline timespec modified(const struct stat& s) { return s.st_mtim; }
    inline timespec read(const struct stat& s) { return s.st_atim; }
    inline qint64   born(int dir, const char* name, const struct stat& s) {
        struct statx x;
        return ::statx(dir, name, AT_SYMLINK_NOFOLLOW | AT_NO_AUTOMOUNT, STATX_BTIME, &x) == 0 && (x.stx_mask & STATX_BTIME) ? x.stx_btime.tv_sec : s.st_mtim.tv_sec;
    }
    inline ssize_t  getOf(const char* path, const char* name, void* to, size_t size) { return ::lgetxattr(path, name, to, size); }
    inline int      setOf(const char* path, const char* name, const QByteArray& v) { return ::lsetxattr(path, name, v.constData(), v.size(), 0); }
    inline int      dropOf(const char* path, const char* name) { return ::lremovexattr(path, name); }
    inline ssize_t  listOf(int f, char* to, size_t size) { return ::flistxattr(f, to, size); }
    inline ssize_t  getOf(int f, const char* name, void* to, size_t size) { return ::fgetxattr(f, name, to, size); }
    inline int      setOf(int f, const char* name, const QByteArray& v) { return ::fsetxattr(f, name, v.constData(), v.size(), 0); }
    inline int      renameNew(const char* from, const char* to) { return ::renameat2(AT_FDCWD, from, AT_FDCWD, to, RENAME_NOREPLACE); }
    inline bool     clone(int in, int out) { return ::ioctl(out, FICLONE, in) == 0; } // btrfs: both share what is on the disk
    inline int      syncAll(int f) { return ::syncfs(f); }
    inline bool     mounted(int dir, const char* name, const struct stat&, dev_t) {
        struct statx x;
        return ::statx(dir, name, AT_SYMLINK_NOFOLLOW | AT_NO_AUTOMOUNT, STATX_TYPE, &x) == 0 && (x.stx_attributes & STATX_ATTR_MOUNT_ROOT);
    }
#else
    inline timespec modified(const struct stat& s) { return s.st_mtimespec; }
    inline timespec read(const struct stat& s) { return s.st_atimespec; }
    inline qint64   born(int, const char*, const struct stat& s) { return s.st_birthtimespec.tv_sec; }
    inline ssize_t  getOf(const char* path, const char* name, void* to, size_t size) { return ::getxattr(path, name, to, size, 0, XATTR_NOFOLLOW); }
    inline int      setOf(const char* path, const char* name, const QByteArray& v) { return ::setxattr(path, name, v.constData(), v.size(), 0, XATTR_NOFOLLOW); }
    inline int      dropOf(const char* path, const char* name) { return ::removexattr(path, name, XATTR_NOFOLLOW); }
    inline ssize_t  listOf(int f, char* to, size_t size) { return ::flistxattr(f, to, size, 0); }
    inline ssize_t  getOf(int f, const char* name, void* to, size_t size) { return ::fgetxattr(f, name, to, size, 0, 0); }
    inline int      setOf(int f, const char* name, const QByteArray& v) { return ::fsetxattr(f, name, v.constData(), v.size(), 0, 0); }
    inline int      renameNew(const char* from, const char* to) { return ::renamex_np(from, to, RENAME_EXCL); }
    inline bool     clone(int, int) { return false; }
    inline int      syncAll(int f) { return ::fsync(f); }
    inline bool     mounted(int, const char*, const struct stat& s, dev_t disk) { return s.st_dev != disk; }
#endif
}
