// pam_dynos_touch.so with a stand-in for fprintd on a private bus and a program that asks as polkit's helper does.
// Usage: touch-test FOLDER_OF_THE_MODULE      (inside dbus-run-session)
#define _GNU_SOURCE
#include <pthread.h>
#include <security/pam_appl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <systemd/sd-bus.h>
#include <time.h>
#include <unistd.h>

static int bad, checks;
static void check(const char *what, int good) { checks++; if (!good) { bad++; printf("FAILED %s\n", what); } }
static void rest(long ms) { nanosleep(&(struct timespec){ms / 1000, ms % 1000 * 1000000}, NULL); }

// ---- fprintd: what the sensor says, and when -------------------------------------------------------
typedef struct { const char *word; int done, after; } Say;
static struct { const Say *plan; int claimed, reading, starts, at, no_finger; long since; } sensor;
#define DEVICE_PATH "/net/reactivated/Fprint/Device/0"

static long now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static int get(sd_bus_message *m, void *d, sd_bus_error *e) { (void)d, (void)e; return sd_bus_reply_method_return(m, "o", DEVICE_PATH); }
static int claim(sd_bus_message *m, void *d, sd_bus_error *e) {
    (void)d;
    const char *who;
    sd_bus_message_read(m, "s", &who);
    if (sensor.claimed || strcmp(who, getenv("USER"))) return sd_bus_error_set(e, "net.reactivated.Fprint.Error.AlreadyInUse", "no");
    sensor.claimed = 1;
    return sd_bus_reply_method_return(m, NULL);
}
static int start(sd_bus_message *m, void *d, sd_bus_error *e) {
    (void)d;
    if (sensor.no_finger || sensor.reading) return sd_bus_error_set(e, "net.reactivated.Fprint.Error.NoEnrolledPrints", "no");
    sensor.reading = 1; sensor.starts++; sensor.since = now();
    return sd_bus_reply_method_return(m, NULL);
}
static int stop(sd_bus_message *m, void *d, sd_bus_error *e) { (void)d, (void)e; sensor.reading = 0; return sd_bus_reply_method_return(m, NULL); }
static int release(sd_bus_message *m, void *d, sd_bus_error *e) { (void)d, (void)e; sensor.claimed = 0; return sd_bus_reply_method_return(m, NULL); }
static int count(sd_bus_message *m, void *d, sd_bus_error *e) { (void)d, (void)e; return sd_bus_reply_method_return(m, "iii", sensor.claimed, sensor.reading, sensor.starts); }

static const sd_bus_vtable manager[] = {SD_BUS_VTABLE_START(0), SD_BUS_METHOD("GetDefaultDevice", "", "o", get, SD_BUS_VTABLE_UNPRIVILEGED), SD_BUS_VTABLE_END};
static const sd_bus_vtable device[] = {
    SD_BUS_VTABLE_START(0), SD_BUS_METHOD("Claim", "s", "", claim, SD_BUS_VTABLE_UNPRIVILEGED), SD_BUS_METHOD("Release", "", "", release, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("VerifyStart", "s", "", start, SD_BUS_VTABLE_UNPRIVILEGED), SD_BUS_METHOD("VerifyStop", "", "", stop, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("Count", "", "iii", count, SD_BUS_VTABLE_UNPRIVILEGED), SD_BUS_SIGNAL("VerifyStatus", "sb", 0), SD_BUS_VTABLE_END};

static void serve(int ready) {
    sd_bus *bus;
    sd_bus_open_user(&bus);
    sd_bus_add_object_vtable(bus, NULL, "/net/reactivated/Fprint/Manager", "net.reactivated.Fprint.Manager", manager, NULL);
    sd_bus_add_object_vtable(bus, NULL, DEVICE_PATH, "net.reactivated.Fprint.Device", device, NULL);
    sd_bus_request_name(bus, "net.reactivated.Fprint", 0);
    if (write(ready, "x", 1) < 0) exit(1);
    for (;;) {
        while (sd_bus_process(bus, NULL) > 0) {}
        const Say *next = sensor.plan ? sensor.plan + sensor.at : NULL;
        if (sensor.reading && next && next->word && now() - sensor.since >= next->after) {
            sensor.at++; sensor.since = now();
            sd_bus_emit_signal(bus, DEVICE_PATH, "net.reactivated.Fprint.Device", "VerifyStatus", "sb", next->word, next->done);
        }
        sd_bus_wait(bus, 10000);
    }
}
static pid_t begin(const Say *plan, int no_finger) {
    int ready[2]; char c;
    if (pipe(ready)) exit(1);
    pid_t child = fork();
    if (!child) { sensor.plan = plan; sensor.no_finger = no_finger; serve(ready[1]); }
    if (read(ready[0], &c, 1) != 1) exit(1);
    close(ready[0]); close(ready[1]);
    return child;
}
static void end(pid_t child) { kill(child, SIGKILL); waitpid(child, NULL, 0); }

// ---- polkit's helper: it reads the answers from a pipe -----------------------------------------------
static FILE *in;
static char heard[1000];
static int talk(int n, const struct pam_message **ask, struct pam_response **answer, void *data) {
    (void)data;
    struct pam_response *r = calloc(n, sizeof *r);
    char line[256];
    for (int i = 0; i < n; i++) {
        strcat(strcat(heard, ask[i]->msg), "|");
        if (ask[i]->msg_style != PAM_PROMPT_ECHO_OFF) continue;
        if (!fgets(line, sizeof line, in)) { free(r); return PAM_CONV_ERR; }
        line[strcspn(line, "\n")] = 0;
        r[i].resp = strdup(line);
    }
    *answer = r;
    return PAM_SUCCESS;
}

static char folder[200];
static struct { const char *words; int after, hang_up, to; } typing;
static void *type(void *d) {
    (void)d;
    rest(typing.after);
    if (typing.words && write(typing.to, typing.words, strlen(typing.words)) < 0) perror("write");
    if (typing.hang_up) close(typing.to);
    return NULL;
}
static long took;
static int ask(const char *words, int after, int hang_up) {
    int pipes[2]; pthread_t hand; pam_handle_t *pam;
    if (pipe(pipes)) exit(1);
    in = fdopen(pipes[0], "r"); heard[0] = 0;
    typing.words = words; typing.after = after; typing.hang_up = hang_up; typing.to = pipes[1];
    pthread_create(&hand, NULL, type, NULL);
    const struct pam_conv conv = {talk, NULL};
    pam_start_confdir("ask", getenv("USER"), &conv, folder, &pam);
    const long then = now();
    const int r = pam_authenticate(pam, 0);
    took = now() - then;
    pam_end(pam, r);
    pthread_join(hand, NULL);
    fclose(in);
    if (!hang_up) close(pipes[1]);
    return r;
}
static int counted(int *claimed, int *reading) {
    sd_bus *bus; sd_bus_message *m = NULL; int starts = -1;
    sd_bus_open_user(&bus);
    if (sd_bus_call_method(bus, "net.reactivated.Fprint", DEVICE_PATH, "net.reactivated.Fprint.Device", "Count", NULL, &m, NULL) >= 0) sd_bus_message_read(m, "iii", claimed, reading, &starts);
    sd_bus_message_unref(m);
    sd_bus_flush_close_unref(bus);
    return starts;
}

// Somebody else on the bus says that the finger is known.
static void *forge(void *d) {
    (void)d;
    sd_bus *bus;
    sd_bus_open_user(&bus);
    for (int i = 0; i < 40; i++) {
        char **names = NULL;
        sd_bus_emit_signal(bus, DEVICE_PATH, "net.reactivated.Fprint.Device", "VerifyStatus", "sb", "verify-match", 1);
        if (sd_bus_list_names(bus, &names, NULL) >= 0)
            for (char **n = names; n && *n; n++) {
                sd_bus_message *m;
                if (**n == ':' && sd_bus_message_new_signal(bus, &m, DEVICE_PATH, "net.reactivated.Fprint.Device", "VerifyStatus") >= 0) {
                    sd_bus_message_append(m, "sb", "verify-match", 1);
                    sd_bus_message_set_destination(m, *n);
                    sd_bus_send(bus, m, NULL);
                    sd_bus_message_unref(m);
                }
                free(*n);
            }
        free(names);
        sd_bus_flush(bus);
        rest(20);
    }
    sd_bus_flush_close_unref(bus);
    return NULL;
}

static void put(const char *name, const char *text, int mode) {
    char path[300];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "w"); fputs(text, f); fclose(f); chmod(path, mode);
}

int main(int argc, char **argv) {
    char text[900];
    int claimed = -1, reading = -1;
    long fastest = 1000;
    if (argc < 2) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    snprintf(folder, sizeof folder, "%s", "/tmp/dynos-touch-XXXXXX");
    if (!mkdtemp(folder)) return 2;
    setenv("DBUS_SYSTEM_BUS_ADDRESS", getenv("DBUS_SESSION_BUS_ADDRESS"), 1);
    if (!getenv("USER")) setenv("USER", "root", 1);
    // The next module stands for pam_unix: it knows one password and asks for it only when nobody did.
    put("judge", "#!/bin/sh\n[ \"$(tr -d '\\0')\" = right ]\n", 0755);
    snprintf(text, sizeof text, "-auth sufficient %s/pam_dynos_touch.so\nauth required pam_exec.so expose_authtok quiet %s/judge\n", argv[1], folder);
    put("ask", text, 0644);

    static const Say known[] = {{"verify-match", 1, 300}, {0}}, second[] = {{"verify-no-match", 1, 300}, {"verify-match", 1, 100}, {0}},
        never[] = {{"verify-no-match", 1, 250}, {"verify-no-match", 1, 10}, {"verify-no-match", 1, 10}, {"verify-match", 1, 10}, {0}},
        wet[] = {{"verify-retry-scan", 0, 250}, {"verify-match", 1, 50}, {0}}, gone[] = {{"verify-disconnected", 1, 250}, {0}}, early[] = {{"verify-match", 1, 0}, {0}}, silent[] = {{0}};
    pid_t p;

    p = begin(known, 0);
    check("a finger is enough, and nobody has to type", ask(NULL, 0, 0) == PAM_SUCCESS && took < 1500);
    check("it asked for both", !strcmp(heard, "Touch ID or password|Password: |"));
    check("the sensor is free again", counted(&claimed, &reading) == 1 && !claimed && !reading);
    end(p);
    for (int i = 0; i < 20; i++) {
        p = begin(early, 0);
        check("a finger that lay there already", ask(NULL, 0, 0) == PAM_SUCCESS && took < 1500);
        if (took < fastest) fastest = took;
        end(p);
    }
    check("and nothing waits once it is known", fastest < 15);

    p = begin(silent, 0);
    check("the right password", ask("right\n", 200, 0) == PAM_SUCCESS && took < 1500);
    check("asked once", !strcmp(heard, "Touch ID or password|Password: |"));
    check("the sensor is free after a password", counted(&claimed, &reading) == 1 && !claimed && !reading);
    check("a wrong password", ask("wrong\n", 50, 0) != PAM_SUCCESS && took < 4000);
    check("no password at all", ask("\n", 50, 0) != PAM_SUCCESS);
    check("the window was closed", ask(NULL, 100, 1) != PAM_SUCCESS && took < 4000);
    check("the sensor is free after that too", counted(&claimed, &reading) > 1 && !claimed && !reading);
    pthread_t liar;
    pthread_create(&liar, NULL, forge, NULL);
    check("the word of another program is not the sensor's", ask("wrong\n", 700, 0) != PAM_SUCCESS && took >= 690);
    pthread_join(liar, NULL);
    end(p);

    p = begin(second, 0);
    check("the second try", ask(NULL, 0, 0) == PAM_SUCCESS);
    check("it said that the first was unknown", !strcmp(heard, "Touch ID or password|Password: |Touch ID does not know this finger: two more tries|"));
    end(p);
    p = begin(never, 0);
    check("three unknown fingers, and a fourth is not looked at", ask("right\n", 900, 0) == PAM_SUCCESS && took >= 890);
    check("then only the password", strstr(heard, "Touch ID is off until the password is given|") != NULL);
    end(p);
    p = begin(wet, 0);
    check("a finger that could not be read", ask(NULL, 0, 0) == PAM_SUCCESS && strstr(heard, "could not read"));
    end(p);
    p = begin(gone, 0);
    check("the sensor went away", ask("right\n", 600, 0) == PAM_SUCCESS && strstr(heard, "is off"));
    end(p);
    p = begin(silent, 1);
    check("nobody enrolled a finger: only the password", ask("right\n", 100, 0) == PAM_SUCCESS && !strstr(heard, "Touch ID"));
    end(p);
    check("no fprintd: only the password", ask("right\n", 100, 0) == PAM_SUCCESS && !strstr(heard, "Touch ID"));

    snprintf(text, sizeof text, "rm -r %s", folder);
    if (system(text)) perror("rm");
    printf("%s: %d of %d\n", bad ? "FAILED touch" : "OK touch", checks - bad, checks);
    return bad != 0;
}
