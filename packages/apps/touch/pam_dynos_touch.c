// pam_dynos_touch.so: a finger or the password, whichever comes first, as on a Mac. For the window that asks for permission:
//
//   -auth      sufficient   pam_dynos_touch.so
//    auth      include      system-auth
//
// pam_fprintd waits for a finger first and only then asks for the password. This one asks for both at once. A finger that fprintd
// knows is enough (PAM_SUCCESS). A password is not judged here: it goes on to the next module (PAM_AUTHTOK), which knows how.
// Without a sensor, or a finger that somebody enrolled, the line is as if it was not there.
//
// While the program waits for the password, a second thread listens to the sensor. When the finger is known it wakes the first one
// with a signal, so whoever asks must stop reading then: polkit's helper does. That is why this is not for sudo or the login.
#define _GNU_SOURCE
#define PAM_SM_AUTH
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <security/pam_ext.h>
#include <security/pam_modules.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <syslog.h>
#include <systemd/sd-bus.h>
#include <time.h>
#include <unistd.h>

#define FPRINT "net.reactivated.Fprint"
#define DEVICE FPRINT ".Device"
enum { TRIES = 3, LISTENS_FOR = 120 };              // tries, and seconds: a question that nobody answers does not keep the sensor on
static const uint64_t PATIENCE = 5 * 1000000ull;    // for an answer of fprintd, in µs

// What the window hears; it knows these words (panels/Permission.js).
#define BOTH "Touch ID or password"
#define UNKNOWN "Touch ID does not know this finger: "        // and how often it may be tried again, so each time is news
#define AGAIN "Touch ID could not read the finger"
#define OVER "Touch ID is off until the password is given"

struct finger {
    pam_handle_t *pam;
    sd_bus *bus;
    char *device, *service;                         // its path, and the name on the bus of who answers for it
    pthread_t asker;
    int stop;                                       // an eventfd: the password was first
    atomic_bool known, answered;
    char result[40];                                // the last word of the sensor, and whether it ended the reading
    int done;
    struct timespec began;
};

static void nothing(int number) { (void)number; }

static void rest(long ms) { nanosleep(&(struct timespec){ms / 1000, ms % 1000 * 1000000}, NULL); }

static long since(const struct timespec *then) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - then->tv_sec) * 1000 + (now.tv_nsec - then->tv_nsec) / 1000000;
}

static void tell(struct finger *f, int style, const char *words) {
    const long early = 200 - since(&f->began);      // the question itself first, in one piece
    if (early > 0) rest(early);
    pam_prompt(f->pam, style, NULL, "%s", words);
}

static int call(struct finger *f, const char *what, const char *word) {
    sd_bus_message *m = NULL;
    int r = sd_bus_message_new_method_call(f->bus, &m, FPRINT, f->device, DEVICE, what);
    if (r >= 0 && word) r = sd_bus_message_append(m, "s", word);
    if (r >= 0) r = sd_bus_call(f->bus, m, PATIENCE, NULL, NULL);
    sd_bus_message_unref(m);
    return r;
}

static int heard(sd_bus_message *m, void *data, sd_bus_error *error) {
    struct finger *f = data;
    const char *result;
    int done;
    (void)error;
    // Every program may send anybody a signal that looks like this one: only fprintd's own word counts.
    const char *from = sd_bus_message_get_sender(m);
    if (!from || strcmp(from, f->service)) return 0;
    if (sd_bus_message_read(m, "sb", &result, &done) >= 0) {
        strncpy(f->result, result, sizeof f->result - 1);
        f->done = done;
    }
    return 0;
}

static void *listen(void *data) {
    struct finger *f = data;
    int left = TRIES;
    while (left > 0) {
        f->result[0] = 0;
        int r;
        while ((r = sd_bus_process(f->bus, NULL)) > 0 && !f->result[0]) {}
        if (r < 0) return NULL;
        if (!f->result[0]) {
            const long wait = LISTENS_FOR * 1000l - since(&f->began);
            struct pollfd on[2] = {{sd_bus_get_fd(f->bus), sd_bus_get_events(f->bus), 0}, {f->stop, POLLIN, 0}};
            if (wait <= 0) break;
            if (poll(on, 2, wait) < 0 && errno != EINTR) return NULL;
            if (on[1].revents) return NULL;
            continue;
        }
        if (!strcmp(f->result, "verify-match")) {
            f->known = true;
            // Again and again: the first may come just before the other thread starts to read. Not a moment longer than it takes.
            while (!f->answered) { pthread_kill(f->asker, SIGUSR1); poll(&(struct pollfd){f->stop, POLLIN, 0}, 1, 20); }
            return NULL;
        }
        if (!strcmp(f->result, "verify-no-match")) {
            if (--left > 0) tell(f, PAM_ERROR_MSG, left == 1 ? UNKNOWN "one more try" : UNKNOWN "two more tries");
        } else if (!strcmp(f->result, "verify-disconnected") || !strcmp(f->result, "verify-unknown-error")) {
            break;
        } else {
            tell(f, PAM_TEXT_INFO, AGAIN);
        }
        if (f->done && left > 0 && (call(f, "VerifyStop", NULL) < 0 || call(f, "VerifyStart", "any") < 0)) break;
    }
    tell(f, PAM_TEXT_INFO, OVER);
    return NULL;
}

// The sensor is ours and reads: true.
static int claim(struct finger *f, const char *user) {
    sd_bus_message *reply = NULL;
    const char *path;
    int r = sd_bus_open_system(&f->bus);
    if (r >= 0) r = sd_bus_call_method(f->bus, FPRINT, "/net/reactivated/Fprint/Manager", FPRINT ".Manager", "GetDefaultDevice", NULL, &reply, NULL);
    if (r >= 0) r = sd_bus_message_read(reply, "o", &path);
    if (r >= 0) r = (f->device = strdup(path)) && (path = sd_bus_message_get_sender(reply)) && (f->service = strdup(path)) ? 0 : -ENOMEM;
    sd_bus_message_unref(reply);
    if (r >= 0) r = sd_bus_match_signal(f->bus, NULL, FPRINT, f->device, DEVICE, "VerifyStatus", heard, f);
    if (r < 0 || call(f, "Claim", user) < 0) return 0;
    if (call(f, "VerifyStart", "any") >= 0) return 1;
    call(f, "Release", NULL);
    return 0;
}

int pam_sm_authenticate(pam_handle_t *pam, int flags, int argc, const char **argv) {
    (void)flags, (void)argc, (void)argv;
    const char *user;
    const void *given = NULL;
    struct finger f = {.pam = pam, .asker = pthread_self(), .stop = -1};
    int answer = PAM_IGNORE;

    if (pam_get_user(pam, &user, NULL) != PAM_SUCCESS || !user || !*user) return PAM_IGNORE;
    if (pam_get_item(pam, PAM_AUTHTOK, &given) == PAM_SUCCESS && given) return PAM_IGNORE;    // there is a password already

    if (claim(&f, user) && (f.stop = eventfd(0, EFD_CLOEXEC)) >= 0) {
        struct sigaction wake = {.sa_handler = nothing}, before;      // no SA_RESTART: reading stops
        sigset_t only, mask;
        pthread_t ear;
        char *words = NULL;
        sigemptyset(&only);
        sigaddset(&only, SIGUSR1);
        sigaction(SIGUSR1, &wake, &before);
        pthread_sigmask(SIG_UNBLOCK, &only, &mask);
        clock_gettime(CLOCK_MONOTONIC, &f.began);
        pam_info(pam, "%s", BOTH);
        if (pthread_create(&ear, NULL, listen, &f) == 0) {
            const int asked = pam_prompt(pam, PAM_PROMPT_ECHO_OFF, &words, "Password: ");
            f.answered = true;
            if (write(f.stop, &(uint64_t){1}, sizeof(uint64_t)) < 0) pam_syslog(pam, LOG_ERR, "eventfd: %m");
            pthread_join(ear, NULL);
            if (f.known) {
                pam_syslog(pam, LOG_INFO, "a finger of %s was recognized", user);
                answer = PAM_SUCCESS;
            } else if (asked != PAM_SUCCESS || !words) {
                answer = PAM_CONV_ERR;
            } else {
                pam_set_item(pam, PAM_AUTHTOK, words);
            }
        }
        if (words) {
            explicit_bzero(words, strlen(words));
            free(words);
        }
        pthread_sigmask(SIG_SETMASK, &mask, NULL);
        sigaction(SIGUSR1, &before, NULL);
        call(&f, "VerifyStop", NULL);
        call(&f, "Release", NULL);
    }
    if (f.stop >= 0) close(f.stop);
    free(f.device);
    free(f.service);
    sd_bus_flush_close_unref(f.bus);
    return answer;
}

int pam_sm_setcred(pam_handle_t *pam, int flags, int argc, const char **argv) {
    (void)pam, (void)flags, (void)argc, (void)argv;
    return PAM_SUCCESS;
}
