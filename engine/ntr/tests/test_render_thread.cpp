// The software renderer's thread against a game that writes VCOUNT (as the DS's wireless code does): melonDS then
// starts the 3D frame again, maybe right when the thread is waking up for it. The barrier at VBlank (FinishRendering)
// must still hold: past it the game writes the polygons that the thread was drawing.
// The renderer's source is compiled here, with its semaphores wrapped to make the thread slow and to watch it.
#include "GPU3D_Soft.h"
#include "GPU_Soft.h"
#include "NDS.h"
#include "Platform.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

static std::thread::id main_thread;
static std::atomic<int> drawing{0};  // the thread took a frame and did not say that it is done
static std::atomic<int> frames{0};
static std::atomic<int> late_ms{0};   // how long it takes to wake up

namespace melonDS::Platform {
static void watched_wait(const char* name, Semaphore* sema) {
    Semaphore_Wait(sema);
    if (std::strcmp(name, "Sema_RenderStart") != 0) return;
    drawing = 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(late_ms));
}
static void watched_post(const char* name, Semaphore* sema, int count = 1) {
    if (std::strcmp(name, "Sema_RenderDone") == 0) {
        frames++;
        drawing = 0;
    }
    Semaphore_Post(sema, count);
}
}  // namespace melonDS::Platform

#define Semaphore_Wait(sema) watched_wait(#sema, sema)
#define Semaphore_Post(sema, ...) watched_post(#sema, sema __VA_OPT__(, ) __VA_ARGS__)
#include NTR_GPU3D_SOFT_CPP
#undef Semaphore_Wait
#undef Semaphore_Post

static melonDS::NDS nds;  // (static: melonDS reads a few fields before it sets them)
static int bad = 0;

static void check(bool ok, const char* what) {
    printf("%s %s\n", ok ? "ok   " : "WRONG", what);
    bad += !ok;
}

// The barrier's part of `count` frames, as GPU::StartScanline calls it; how often the thread was still at work after it.
static int play(melonDS::SoftRenderer3D& r, int count) {
    int early = 0;
    for (int i = 0; i < count; i++) {
        r.RenderFrame();
        r.FinishRendering();
        early += drawing;
    }
    return early;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    melonDS::SoftRenderer parent(nds);
    melonDS::SoftRenderer3D r(nds.GPU.GPU3D, parent);
    r.SetThreaded(true);
    r.FinishRendering();
    late_ms = 2;
    check(play(r, 10) == 0, "frames one after the other");

    r.RenderFrame();
    while (!drawing) std::this_thread::yield();  // the thread took the frame, and did not start on it yet
    r.RestartFrame();
    r.FinishRendering();
    check(!drawing, "a frame started again while the thread wakes up");
    check(play(r, 20) == 0, "and the frames after it");

    // VCOUNT written once more in the same frame, and then just before VBlank, which comes with the frame aborted.
    r.RenderFrame();
    r.RestartFrame();
    r.RestartFrame();
    r.RenderFrame();
    nds.GPU.GPU3D.AbortFrame = true;
    r.FinishRendering();
    check(!drawing, "at VBlank with the frame aborted");
    r.RestartFrame();
    nds.GPU.GPU3D.AbortFrame = false;
    r.FinishRendering();
    check(!drawing && play(r, 20) == 0, "and the frames after that");

    // Off and on with a frame on the way: nothing waits for a thread that is gone, and the next one draws only what is
    // asked of it.
    int early = 0, extra = 0;
    for (int i = 0; i < 20; i++) {
        r.RenderFrame();
        r.SetThreaded(false);
        r.FinishRendering();
        drawing = 0;  // (the call to end wakes the thread up too)
        const int before = frames;
        r.SetThreaded(true);
        r.FinishRendering();
        early += play(r, 2);
        extra += frames - before - 3;
    }
    check(early == 0, "the thread turned off and on");
    check(extra == 0, "with no frame drawn twice");
    return bad != 0;
}
