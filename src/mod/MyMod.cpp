// EpicHit Test v3 - diagnosis only, no hooks.
// v2 found no hook target; this checks whether class names exist in the game.
#include "mod/MyMod.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#include <pl/Mod.hpp>
#include <pl/memory/Vtable.hpp>

namespace {

void diagnose() {
    FILE *out = std::fopen("/storage/emulated/0/Android/media/org.levimc.launcher/epichit.txt", "w");
    if (!out) return;
    std::fprintf(out, "EpicHit v3\n");

    const char *names[] = {"8GameMode", "12SurvivalMode", "6Player", "3Mob"};
    int found[4]{};
    int parts = 0;
    char line[1024], shown[1024] = "";
    if (FILE *maps = std::fopen("/proc/self/maps", "r")) {
        while (std::fgets(line, sizeof line, maps)) {
            unsigned long from, to;
            char perm[5];
            const char *path = std::strchr(line, '/');
            if (!path || !std::strstr(path, "minecraftpe.so")) continue;
            if (std::sscanf(line, "%lx-%lx %4s", &from, &to, perm) != 3 || perm[0] != 'r') continue;
            ++parts;
            if (std::strcmp(shown, path) != 0) {
                std::snprintf(shown, sizeof shown, "%s", path);
                std::fprintf(out, "lib %s", path);
            }
            for (int i = 0; i < 4; ++i)
                if (memmem(reinterpret_cast<void *>(from), to - from, names[i], std::strlen(names[i]) + 1))
                    ++found[i];
        }
        std::fclose(maps);
    }
    std::fprintf(out, "parts %d\n", parts);
    for (int i = 0; i < 4; ++i) {
        std::fprintf(out, "%s text=%d slot2=%d slot16=%d\n", names[i], found[i],
                     pl::memory::resolveVtableFunction(names[i], 2, "libminecraftpe.so") != 0,
                     pl::memory::resolveVtableFunction(names[i], 16, "libminecraftpe.so") != 0);
        std::fflush(out);
    }
    std::fprintf(out, "done\n");
    std::fclose(out);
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
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        diagnose();
    }).detach();
    return true;
}

bool ClangeMeMod::disable() { return true; }

bool ClangeMeMod::unload() { return true; }

} // namespace clange_me
