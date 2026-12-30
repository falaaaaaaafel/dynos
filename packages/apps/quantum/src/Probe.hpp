// What the programs of a session are doing: asked of the system, and only while someone looks.
#pragma once
#include <QString>
#include <sys/types.h>
#include <vector>

struct Process {
    pid_t   id = 0, session = 0;
    QString name;
    double  seconds = 0;               // of the processor, since it began
    qint64  memory  = 0;               // bytes
};
std::vector<Process> processes(pid_t session);

QString folderOf(pid_t process);
QString branchOf(QString folder);      // of git; the first letters of the commit if there is no branch
