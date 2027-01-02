/* Starts the compositor with the right to go first (CAP_SYS_NICE; dynos/First.hpp says what for). The package gives the right to this
 * small program and not to Hyprland: a program with rights of its own in its file is kept from the bus of its user by the libraries, and
 * then no app has menus in the bar. What is handed on here, Hyprland takes away from everything that it starts.
 * Without the right (a file system that does not keep it, an installation in a container) Hyprland starts all the same. */
#include <linux/capability.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(int count, char** args) {
    struct __user_cap_header_struct head = {_LINUX_CAPABILITY_VERSION_3, 0};
    struct __user_cap_data_struct   data[2] = {0};
    if (!syscall(SYS_capget, &head, data) && (data[0].permitted & 1U << CAP_SYS_NICE)) {
        data[0].inheritable |= 1U << CAP_SYS_NICE;
        if (!syscall(SYS_capset, &head, data))
            prctl(PR_CAP_AMBIENT, PR_CAP_AMBIENT_RAISE, CAP_SYS_NICE, 0, 0);
    }
    /* start-hyprland wants it to end with itself, and the kernel forgets that for a program with rights. */
    for (int i = 1; i < count; ++i)
        if (!strcmp(args[i], "--watchdog-fd"))
            prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (count > 0)
        args[0] = "Hyprland";
    execv("/usr/bin/Hyprland", args);
    perror("/usr/bin/Hyprland");
    return 127;
}
