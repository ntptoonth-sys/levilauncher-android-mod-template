// EpicHit Test v2 - checks that attacks can be hooked on Android.
// Writes counters to Android/media/org.levimc.launcher/epichit.txt
// ("break" = control test). v1 crashed inside pl::modmenu::registerModule, so no ModMenu here.
// GameMode vtable slots (Itanium ABI): startDestroyBlock=2, attack=16
// (order taken from LeviLamina's GameMode.h). Change them here if wrong.
#include "mod/MyMod.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Vtable.hpp>

namespace {

constexpr const char *kLib = "libminecraftpe.so";
constexpr const char *kOut = "/storage/emulated/0/Android/media/org.levimc.launcher/epichit.txt";

std::atomic<int> gAttacks{0};
std::atomic<int> gBreaks{0};
std::atomic<int> gHooks{0};

void report() {
    if (FILE *f = std::fopen(kOut, "w")) {
        std::fprintf(f, "EpicHit v2\nhooks %d\nattack %d\nbreak %d\n",
                     gHooks.load(), gAttacks.load(), gBreaks.load());
        std::fclose(f);
    }
}

// Arguments are passed through untouched (all are pointers or small integers).
using Fn = uintptr_t (*)(void *, void *, uintptr_t, void *);
Fn gOrig[4]{};

template <int I, bool IsAttack>
uintptr_t detour(void *self, void *a, uintptr_t b, void *c) {
    if (IsAttack) ++gAttacks; else ++gBreaks;
    return gOrig[I](self, a, b, c);
}

bool hookSlot(const char *type, size_t slot, Fn replacement, int index, uintptr_t &seen) {
    auto target = pl::memory::resolveVtableFunction(type, slot, kLib);
    if (!target || target == seen) return false; // missing, or same function as base class
    seen = target;
    if (pl::memory::hook(reinterpret_cast<void *>(target), reinterpret_cast<void *>(replacement),
                         reinterpret_cast<void **>(&gOrig[index])) != 0)
        return false;
    ++gHooks;
    return true;
}

void installHooks() {
    uintptr_t attack = 0, destroy = 0;
    hookSlot("8GameMode", 16, detour<0, true>, 0, attack);
    hookSlot("12SurvivalMode", 16, detour<1, true>, 1, attack);
    hookSlot("8GameMode", 2, detour<2, false>, 2, destroy);
    hookSlot("12SurvivalMode", 2, detour<3, false>, 3, destroy);
}

} // namespace

namespace clange_me {

ClangeMeMod &ClangeMeMod::instance() {
    static ClangeMeMod instance;
    return instance;
}

ClangeMeMod::ClangeMeMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool ClangeMeMod::load() { return true; }

bool ClangeMeMod::enable() {
    static std::atomic<bool> started{false};
    if (started.exchange(true)) return true;

    // The game library may not be loaded yet, so retry for a while.
    std::thread([] {
        for (int i = 0; i < 1800; ++i) {
            if (gHooks.load() == 0) installHooks();
            report();
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }).detach();
    return true;
}

bool ClangeMeMod::disable() { return true; }

bool ClangeMeMod::unload() { return true; }

} // namespace clange_me
