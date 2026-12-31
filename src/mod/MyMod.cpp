// EF Dump v5 - copies your own libminecraftpe.so into gzip parts for analysis.
#include "mod/MyMod.h"

#include <chrono>
#include <cstdio>
#include <dlfcn.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <vector>

#include <pl/Mod.hpp>

namespace {

const char *kDir = "/storage/emulated/0/Android/media/org.levimc.launcher/efdump";

void status(const std::string &text) {
    if (FILE *out = std::fopen((std::string(kDir) + "/status.txt").c_str(), "w")) {
        std::fputs(text.c_str(), out);
        std::fclose(out);
    }
}

std::string findLib() {
    std::string found;
    if (FILE *maps = std::fopen("/proc/self/maps", "r")) {
        char line[1024];
        while (std::fgets(line, sizeof(line), maps)) {
            std::string s = line;
            const auto slash = s.find('/');
            if (slash == std::string::npos || s.find("libminecraftpe.so") == std::string::npos) continue;
            found = s.substr(slash, s.find_last_not_of('\n') - slash + 1);
            break;
        }
        std::fclose(maps);
    }
    return found;
}

void run() {
    std::this_thread::sleep_for(std::chrono::seconds(15));
    mkdir(kDir, 0775);
    void *z = dlopen("libz.so", RTLD_NOW);
    if (!z) return status("error: no libz");
    auto gzopen = reinterpret_cast<void *(*)(const char *, const char *)>(dlsym(z, "gzopen"));
    auto gzwrite = reinterpret_cast<int (*)(void *, const void *, unsigned)>(dlsym(z, "gzwrite"));
    auto gzclose = reinterpret_cast<int (*)(void *)>(dlsym(z, "gzclose"));
    const std::string lib = findLib();
    FILE *in = std::fopen(lib.c_str(), "rb");
    if (!in) return status("error: cannot open " + lib);

    std::vector<char> buffer(1 << 20);
    int part = 0;
    bool more = true;
    while (more) {
        const std::string name = std::string(kDir) + "/mc_part" + std::to_string(++part) + ".gz";
        void *out = gzopen(name.c_str(), "wb6");
        if (!out) return status("error: cannot write part");
        status("working part " + std::to_string(part));
        for (int mb = 0; mb < 48; ++mb) {
            const size_t got = std::fread(buffer.data(), 1, buffer.size(), in);
            if (got && gzwrite(out, buffer.data(), static_cast<unsigned>(got)) != static_cast<int>(got))
                return status("error: write failed (storage full?)");
            if (got < buffer.size()) { more = false; break; }
        }
        if (gzclose(out) != 0) return status("error: close failed");
    }
    std::fclose(in);
    status("done, parts " + std::to_string(part) + "\n" + lib);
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
