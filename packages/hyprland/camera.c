// Which apps look through a camera now. The kernel tells when somebody opens or closes one (inotify on /dev/video*), so this
// sleeps until that happens; only then it looks who holds it. It ends with the shell that reads it.
//   camera        one line for each change: the names of the programs, with a tab between them; an empty line: nobody
//   camera once   only how it is now
// Nothing else tells this: PipeWire knows the apps that ask it for the picture, and most of them open the camera themselves.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/prctl.h>
#include <unistd.h>

#define SETTLE 400             // ms: a program that only asks what a camera can do has closed it again by then
#define ROOM   1024            // for all names

static int camera(const char *name) { return !strncmp(name, "video", 5) && name[5] >= '0' && name[5] <= '9'; }

static int holds(int proc, const char *pid) {
    char path[64], to[64];
    snprintf(path, sizeof path, "%.20s/fd", pid);
    int  at = openat(proc, path, O_RDONLY | O_DIRECTORY | O_CLOEXEC), found = 0;
    DIR *fds = at < 0 ? NULL : fdopendir(at);
    if (!fds) {
        if (at >= 0) close(at);
        return 0;
    }
    for (struct dirent *e; !found && (e = readdir(fds));) {
        ssize_t n = readlinkat(at, e->d_name, to, sizeof to - 1);
        if (n > 10) to[n] = 0, found = !strncmp(to, "/dev/", 5) && camera(to + 5);
    }
    closedir(fds);
    return found;
}

// The names of those that hold one, each once.
static void look(char *out) {
    *out = 0;
    DIR *proc = opendir("/proc");
    if (!proc) return;
    for (struct dirent *e; (e = readdir(proc));) {
        if (*e->d_name < '0' || *e->d_name > '9' || !holds(dirfd(proc), e->d_name)) continue;
        char path[64], name[32] = "", mine[36];
        snprintf(path, sizeof path, "%.20s/comm", e->d_name);
        int fd = openat(dirfd(proc), path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        ssize_t n = read(fd, name, sizeof name - 1);
        close(fd);
        if (n <= 0) continue;
        name[strcspn(name, "\n")] = 0;
        for (char *c = name; *c; c++)
            if ((unsigned char)*c < 32) *c = ' ';
        snprintf(mine, sizeof mine, "%s\t", name);
        if (!strstr(out, mine) && strlen(out) + strlen(mine) < ROOM) strcat(out, mine);
    }
    closedir(proc);
}

static void watch(int in) {
    DIR *dev = opendir("/dev");
    if (!dev) return;
    for (struct dirent *e; (e = readdir(dev));) {
        char path[280];
        if (!camera(e->d_name)) continue;
        snprintf(path, sizeof path, "/dev/%s", e->d_name);
        inotify_add_watch(in, path, IN_OPEN | IN_CLOSE);           // one that is watched already stays so
    }
    closedir(dev);
}

int main(int argc, char **argv) {
    char now[ROOM], said[ROOM] = "?";
    if (argc > 1 && !strcmp(argv[1], "once")) return look(now), puts(now), 0;
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    int in = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    if (in < 0 || inotify_add_watch(in, "/dev", IN_CREATE) < 0) return perror("camera"), 1;
    watch(in);
    for (;;) {
        look(now);
        if (strcmp(now, said)) {
            strcpy(said, now);
            if (puts(now) < 0 || fflush(stdout)) return 0;
        }
        struct pollfd wait[2] = { { in, POLLIN, 0 }, { STDOUT_FILENO, 0, 0 } };
        int           due = 0;
        while (!due) {
            _Alignas(struct inotify_event) char room[4096];
            if (poll(wait, 2, -1) < 0 && errno != EINTR) return 1;
            if (wait[1].revents & (POLLERR | POLLHUP)) return 0;    // nobody reads any more
            for (ssize_t n; (n = read(in, room, sizeof room)) > 0;)
                for (char *p = room; p < room + n;) {
                    struct inotify_event *e = (void *)p;
                    if (!(e->mask & IN_CREATE)) due = 1;
                    else if (e->len && camera(e->name)) watch(in), due = 1;
                    p += sizeof *e + e->len;
                }
        }
        // All that follows at once is one change.
        usleep(SETTLE * 1000);
        char rest[4096];
        while (read(in, rest, sizeof rest) > 0) watch(in);
    }
}
