#include "First.hpp"

#include "../desktop/view/LayerSurface.hpp"
#include "../desktop/view/WLSurface.hpp"
#include "../protocols/core/Compositor.hpp"
#include "../protocols/types/SurfaceState.hpp"
#include "../render/OpenGL.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl32.h>
#include <atomic>
#include <csignal>
#include <fcntl.h>
#include <format>
#include <hyprutils/utils/ScopeGuard.hpp>
#include <linux/capability.h>
#include <sched.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>

using namespace Dynos;
using namespace Render::GL;

namespace {
    struct SFirst {
        bool                  may = false, processor = false;
        int                   in = -1; // the thread reads fences from the other end
        EGLContext            context = EGL_NO_CONTEXT;
        std::thread           lifter;
        std::atomic<uint64_t> lifted = 0;
    };
    SFirst g_first;
}

static bool mayGoFirst() {
    __user_cap_header_struct head{.version = _LINUX_CAPABILITY_VERSION_3, .pid = 0};
    __user_cap_data_struct   data[2]{};
    return syscall(SYS_capget, &head, data) == 0 && (data[CAP_SYS_NICE / 32].effective & (1U << (CAP_SYS_NICE % 32)));
}

// Before every program that only computes. Programs that it starts do not inherit it.
static bool atOnce() {
    const sched_param ONE{.sched_priority = 1};
    return sched_setscheduler(0, SCHED_RR | SCHED_RESET_ON_FORK, &ONE) == 0;
}

// What was done with the right stays. Given back, because the kernel hides a process that has more rights than its user from everything
// else of that user. Each thread has its own.
static void giveBack() {
    __user_cap_header_struct head{.version = _LINUX_CAPABILITY_VERSION_3, .pid = 0};
    __user_cap_data_struct   data[2]{};
    if (syscall(SYS_capget, &head, data) != 0)
        return;
    auto& its = data[CAP_SYS_NICE / 32];
    for (auto* set : {&its.effective, &its.permitted, &its.inheritable})
        *set &= ~(1U << (CAP_SYS_NICE % 32));
    syscall(SYS_capset, &head, data);
}

static void liftAll(int from, EGLDisplay display, EGLContext context) {
    atOnce();
    giveBack();
    const auto& PROC = g_pHyprOpenGL->m_proc;
    if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) {
        close(from);
        return;
    }
    GLuint picture = 0, frame = 0; // one pixel: the driver sends nothing if nothing is drawn
    glGenTextures(1, &picture);
    glBindTexture(GL_TEXTURE_2D, picture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 1, 1);
    glGenFramebuffers(1, &frame);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture, 0);
    for (int fence = -1; read(from, &fence, sizeof(fence)) == sizeof(fence);) {
        const EGLint ABOUT[] = {EGL_SYNC_NATIVE_FENCE_FD_ANDROID, fence, EGL_NONE};
        const auto   SYNC    = PROC.eglCreateSyncKHR(display, EGL_SYNC_NATIVE_FENCE_ANDROID, ABOUT);
        if (SYNC == EGL_NO_SYNC_KHR) { // else the fence is its
            close(fence);
            continue;
        }
        PROC.eglWaitSyncKHR(display, SYNC, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glFlush();
        PROC.eglDestroySyncKHR(display, SYNC);
        g_first.lifted++;
    }
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    close(from);
}

void Dynos::startFirst() {
    g_first.may = mayGoFirst();
    if (!g_first.may || g_first.in >= 0)
        return;
    const Hyprutils::Utils::CScopeGuard DONE([] { giveBack(); });
    g_first.processor = atOnce();

    const auto DISPLAY = g_pHyprOpenGL->m_eglDisplay;
    if (!g_pHyprOpenGL->m_exts.IMG_context_priority)
        return;
    const EGLint ABOUT[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_CONTEXT_PRIORITY_LEVEL_IMG, EGL_CONTEXT_PRIORITY_HIGH_IMG, EGL_NONE};
    g_first.context      = eglCreateContext(DISPLAY, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, ABOUT);
    int ends[2];
    if (g_first.context == EGL_NO_CONTEXT || pipe2(ends, O_CLOEXEC) != 0)
        return;
    g_first.in = ends[1];
    fcntl(g_first.in, F_SETFL, O_NONBLOCK); // never waits for the thread: a picture that is not lifted comes as before
    sigset_t all, before;                   // signals are for the compositor's own thread
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &before);
    g_first.lifter = std::thread(liftAll, ends[0], DISPLAY, g_first.context);
    pthread_sigmask(SIG_SETMASK, &before, nullptr);
}

void Dynos::stopFirst() {
    if (g_first.in < 0)
        return;
    close(g_first.in);
    g_first.in = -1;
    if (g_first.lifter.joinable())
        g_first.lifter.join();
    eglDestroyContext(g_pHyprOpenGL->m_eglDisplay, g_first.context);
    g_first.context = EGL_NO_CONTEXT;
}

void Dynos::lift(CWLSurfaceResource& surface, SSurfaceState& state) {
    if (g_first.in < 0 || !state.buffer)
        return;
    const auto SURFACE = Desktop::View::CWLSurface::fromResource(surface.m_self.lock());
    const auto PANEL   = SURFACE ? Desktop::View::CLayerSurface::fromView(SURFACE->view()) : nullptr;
    if (!PANEL || !PANEL->m_namespace.starts_with("dyno")) // of the desktop or the island
        return;
    const auto SEND = [](Hyprutils::OS::CFileDescriptor&& fence) {
        if (!fence.isValid() || fence.isReadable()) // it is done already
            return;
        int fd = fence.take();
        if (write(g_first.in, &fd, sizeof(fd)) != sizeof(fd))
            close(fd);
    };
    if (state.updated.bits.acquire)
        SEND(state.acquire.exportAsFD());
    else
        for (const auto& fd : state.buffer->m_syncFds)
            SEND(fd.duplicate());
}

std::string Dynos::sayFirst() {
    return std::format("first: {}, processor {}, {} pictures of panels lifted", g_first.may ? "may" : "may not (no CAP_SYS_NICE)", g_first.processor ? "at once" : "in turn", g_first.lifted.load());
}
