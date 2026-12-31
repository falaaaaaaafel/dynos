#include "Probe.hpp"

#include <QDir>
#include <QFile>
#include <unistd.h>
#ifdef Q_OS_MACOS
#include <libproc.h>
#include <mach/mach_time.h>
#endif

#ifdef Q_OS_MACOS
std::vector<Process> processes(pid_t session) {
    static const double tick = [] { mach_timebase_info_data_t t; mach_timebase_info(&t); return 1e-9 * t.numer / t.denom; }();
    std::vector<pid_t>  ids(4096);
    ids.resize(size_t(std::max(0, proc_listallpids(ids.data(), int(ids.size() * sizeof(pid_t))))));
    std::vector<Process> out;
    for (const pid_t id : ids) {
        proc_taskallinfo info;
        if (getsid(id) == session && proc_pidinfo(id, PROC_PIDTASKALLINFO, 0, &info, sizeof info) == sizeof info)
            out.push_back({id, session, QString::fromUtf8(info.pbsd.pbi_name[0] ? info.pbsd.pbi_name : info.pbsd.pbi_comm),
                           double(info.ptinfo.pti_total_user + info.ptinfo.pti_total_system) * tick, qint64(info.ptinfo.pti_resident_size)});
    }
    return out;
}

QString folderOf(pid_t process) {
    proc_vnodepathinfo info;
    return proc_pidinfo(process, PROC_PIDVNODEPATHINFO, 0, &info, sizeof info) == sizeof info ? QString::fromUtf8(info.pvi_cdir.vip_path) : QString();
}
#else
std::vector<Process> processes(pid_t session) {
    static const double tick = 1.0 / double(sysconf(_SC_CLK_TCK));
    static const qint64 page = sysconf(_SC_PAGESIZE);
    std::vector<Process> out;
    for (const QString& id : QDir("/proc").entryList(QDir::Dirs)) {
        if (!id[0].isDigit() || getsid(pid_t(id.toInt())) != session) // hundreds of files a second for the few that are ours
            continue;
        QFile file("/proc/" + id + "/stat");
        if (!file.open(QIODevice::ReadOnly))
            continue;
        // id (name) state parent group session …: the name may have spaces and brackets in it.
        const QByteArray stat = file.readAll();
        const auto       rest = stat.mid(stat.lastIndexOf(')') + 2).split(' ');
        if (rest.size() < 22 || rest[3].toInt() != session)
            continue;
        const qsizetype name = stat.indexOf('(') + 1;
        out.push_back({pid_t(id.toInt()), session, QString::fromUtf8(stat.mid(name, stat.lastIndexOf(')') - name)),
                       (rest[11].toDouble() + rest[12].toDouble()) * tick, rest[21].toLongLong() * page});
    }
    return out;
}

QString folderOf(pid_t process) { return QFile::symLinkTarget("/proc/" + QString::number(process) + "/cwd"); }
#endif

QString branchOf(QString folder) {
    const auto first = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.read(1024)).section('\n', 0, 0) : QString();
    };
    for (QDir dir(folder); !folder.isEmpty(); folder = dir.path()) {
        QString git = dir.filePath(".git");
        if (const QString link = first(git); link.startsWith("gitdir: ")) // a worktree or a submodule
            git = QDir(dir.path()).absoluteFilePath(link.mid(8));
        if (const QString head = first(git + "/HEAD"); !head.isEmpty())
            return head.startsWith("ref: ") ? head.section('/', 2) : head.left(7);
        if (dir.isRoot() || !dir.cdUp())
            break;
    }
    return {};
}
