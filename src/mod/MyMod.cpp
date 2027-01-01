// EF Buttons v6 - step 1: draw 3 on-screen buttons and read touches on them.
// The buttons do NOT control the game yet; this only proves drawing and touch work.
//   R (red)   = battle mode (tap to switch on/off, white frame when on)
//   D (blue)  = dodge   (lights up while held)
//   G (green) = guard   (lights up while held)
// A small white dot marks where the last touch was read (to check alignment).
#include "mod/MyMod.h"

#include <atomic>
#include <dlfcn.h>

#include <pl/Input.hpp>
#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>

namespace {

struct Button {
    float x, y;            // position as a fraction of the screen (top-left corner)
    float r, g, b;
    const char *letter;    // 3x5 bitmap
    std::atomic<int> pointer{-1};
};

Button gButtons[3] = {
    {0.66f, 0.22f, 0.75f, 0.15f, 0.15f, "11.1.111.1.11.1"}, // R
    {0.76f, 0.22f, 0.15f, 0.35f, 0.80f, "11.1.11.11.111."}, // D
    {0.86f, 0.22f, 0.15f, 0.60f, 0.20f, ".111..1.11.1.11"}, // G
};
constexpr float kSize = 0.13f; // button side, fraction of screen height

std::atomic<int> gW{0}, gH{0}, gTouchX{-100}, gTouchY{-100};
std::atomic<bool> gBattle{false};

struct Gl {
    void (*enable)(unsigned);
    void (*disable)(unsigned);
    unsigned char (*isEnabled)(unsigned);
    void (*scissor)(int, int, int, int);
    void (*clearColor)(float, float, float, float);
    void (*clear)(unsigned);
    void (*colorMask)(unsigned char, unsigned char, unsigned char, unsigned char);
    void (*getIntegerv)(unsigned, int *);
    void (*getFloatv)(unsigned, float *);
    void (*getBooleanv)(unsigned, unsigned char *);
    void (*bindFramebuffer)(unsigned, unsigned);
} gl;

int (*querySurface)(void *, void *, int, int *) = nullptr;
using SwapFn = unsigned (*)(void *, void *);
void *gOriginalSwap = nullptr;

// x,y from the top-left corner, like touch coordinates
void rect(int x, int y, int w, int h, float r, float g, float b) {
    gl.scissor(x, gH.load() - y - h, w, h);
    gl.clearColor(r, g, b, 1.0f);
    gl.clear(0x4000); // color buffer
}

void draw() {
    const int w = gW.load(), h = gH.load();
    int box[4], fbo = 0;
    float color[4];
    unsigned char mask[4];
    const bool scissorWasOn = gl.isEnabled(0x0C11);
    gl.getIntegerv(0x0C10, box);
    gl.getFloatv(0x0C22, color);
    gl.getBooleanv(0x0C23, mask);
    gl.getIntegerv(0x8CA6, &fbo);
    gl.bindFramebuffer(0x8D40, 0);
    gl.enable(0x0C11);
    gl.colorMask(1, 1, 1, 1);

    const int size = static_cast<int>(h * kSize);
    for (int i = 0; i < 3; ++i) {
        Button &btn = gButtons[i];
        const int x = static_cast<int>(w * btn.x), y = static_cast<int>(h * btn.y);
        const bool held = btn.pointer.load() >= 0;
        const float k = held ? 1.35f : 1.0f;
        if (i == 0 && gBattle.load()) rect(x - 6, y - 6, size + 12, size + 12, 1, 1, 1);
        rect(x, y, size, size, btn.r * k, btn.g * k, btn.b * k);
        const int px = size / 7;
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col < 3; ++col)
                if (btn.letter[row * 3 + col] == '1')
                    rect(x + px * 2 + col * px, y + px + row * px, px, px, 1, 1, 1);
    }
    rect(gTouchX.load() - 6, gTouchY.load() - 6, 12, 12, 1, 1, 1);

    gl.bindFramebuffer(0x8D40, static_cast<unsigned>(fbo));
    gl.scissor(box[0], box[1], box[2], box[3]);
    gl.clearColor(color[0], color[1], color[2], color[3]);
    gl.colorMask(mask[0], mask[1], mask[2], mask[3]);
    if (!scissorWasOn) gl.disable(0x0C11);
}

unsigned swapDetour(void *display, void *surface) {
    int w = 0, h = 0;
    querySurface(display, surface, 0x3057, &w);
    querySurface(display, surface, 0x3056, &h);
    if (w > h && h > 200) { // only the landscape game surface
        gW = w;
        gH = h;
        draw();
    }
    return reinterpret_cast<SwapFn>(gOriginalSwap)(display, surface);
}

bool onTouch(const pl::input::TouchEvent &e) {
    const int action = e.action & 0xff;
    const bool down = action == 0 || action == 5;
    const bool up = action == 1 || action == 6 || action == 3;
    const int w = gW.load(), h = gH.load();
    if (down) {
        gTouchX = static_cast<int>(e.x);
        gTouchY = static_cast<int>(e.y);
        const float size = h * kSize;
        for (int i = 0; i < 3; ++i) {
            Button &btn = gButtons[i];
            const float x = w * btn.x, y = h * btn.y;
            if (e.x >= x && e.x <= x + size && e.y >= y && e.y <= y + size) {
                btn.pointer = e.pointerId;
                if (i == 0) gBattle = !gBattle.load();
                return true; // do not pass this touch to the game
            }
        }
        return false;
    }
    for (Button &btn : gButtons) {
        if (btn.pointer.load() == e.pointerId) {
            if (up) btn.pointer = -1;
            return true;
        }
    }
    return false;
}

template <class T> bool load(void *lib, const char *name, T &out) {
    out = reinterpret_cast<T>(dlsym(lib, name));
    return out != nullptr;
}

bool install() {
    static bool done = false;
    if (done) return true;
    void *egl = dlopen("libEGL.so", RTLD_NOW);
    void *es = dlopen("libGLESv2.so", RTLD_NOW);
    if (!egl || !es) return false;
    void *swap = dlsym(egl, "eglSwapBuffers");
    const bool ok = swap && load(egl, "eglQuerySurface", querySurface) &&
        load(es, "glEnable", gl.enable) && load(es, "glDisable", gl.disable) &&
        load(es, "glIsEnabled", gl.isEnabled) && load(es, "glScissor", gl.scissor) &&
        load(es, "glClearColor", gl.clearColor) && load(es, "glClear", gl.clear) &&
        load(es, "glColorMask", gl.colorMask) && load(es, "glGetIntegerv", gl.getIntegerv) &&
        load(es, "glGetFloatv", gl.getFloatv) && load(es, "glGetBooleanv", gl.getBooleanv) &&
        load(es, "glBindFramebuffer", gl.bindFramebuffer);
    if (!ok) return false;
    if (pl::memory::hook(swap, reinterpret_cast<void *>(&swapDetour), &gOriginalSwap) != 0) return false;
    pl::input::registerTouchCallback(onTouch);
    done = true;
    return true;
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
    return install();
}

bool ClangeMeMod::disable() { return true; }

bool ClangeMeMod::unload() { return true; }

} // namespace clange_me
