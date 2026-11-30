#include <functional>
#include <z64.h>

extern "C" {
extern PlayState* gPlayState;
}

// overload wrapper to assume globally available parameters to normalize expected signature
std::function<void()> AssumeGlobal(void (*wrappedFunc)(PlayState*, GraphicsContext* gfxCtx)) {
    return [wrappedFunc](void) { wrappedFunc(gPlayState, gPlayState->state.gfxCtx); };
}
// overload wrapper to assume globally available parameters to normalize expected signature
std::function<void()> AssumeGlobal(void (*wrappedFunc)(PlayState*, u16 pageIndex), u16 pageIndex) {
    return [wrappedFunc, pageIndex](void) { wrappedFunc(gPlayState, pageIndex); };
}

// overload wrapper to assume globally available parameters to normalize expected signature
std::function<void()> AssumeGlobal(void (*wrappedFunc)(PlayState*)) {
    return [wrappedFunc]() { wrappedFunc(gPlayState); };
}
