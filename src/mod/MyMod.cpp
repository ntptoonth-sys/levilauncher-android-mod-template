// EpicHit Test v4 - counts attacks only.
// Signature from QYCottage/BedrockTools (MIT), as used in sang765/levibatone.
#include "mod/MyMod.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

namespace {

std::atomic<int> attacks{0};

using AttackFn = bool (*)(void *, void *, bool, const void *);
AttackFn original = nullptr;

bool detour(void *gameMode, void *target, bool predictive, const void *hit) {
    ++attacks;
    return original(gameMode, target, predictive, hit);
}

const char *kSig = "? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 58 D0 3B D5 F3 03 00 AA F4 03 03 AA ? ? ? F9 F5 03 02 2A";

void run() {
    std::this_thread::sleep_for(std::chrono::seconds(20));
    const auto address = pl::memory::resolveSignature(kSig, "libminecraftpe.so");
    int result = -1;
    if (address)
        result = pl::memory::hook(reinterpret_cast<void *>(address),
                                  reinterpret_cast<void *>(&detour),
                                  reinterpret_cast<void **>(&original));
    for (;;) {
        if (FILE *out = std::fopen("/storage/emulated/0/Android/media/org.levimc.launcher/epichit.txt", "w")) {
            std::fprintf(out, "EpicHit v4\nfound %d\nhook %d\nattack %d\n",
                         address != 0, result, attacks.load());
            std::fclose(out);
        }
        std::this_thread::sleep_for(std::chrono::seconds(3));
    }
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
    std::thread(run).detach();
    return true;
}

bool ClangeMeMod::disable() { return true; }

bool ClangeMeMod::unload() { return true; }

} // namespace clange_me
