#pragma once
#include <functional>
#include <optional>
#include <type_traits>

struct SubscreenOpts {
    std::string name;
    std::function<void()> drawPageFunc;
    void* nameTex;
    std::optional<Vtx*> bgVtx;
    std::optional<void**> titleTex;
    bool drawCursor = false;
    u16 vanillaIndex = (u16)-1;
    u16 textureFilter = false;
    bool runPostDraw = false;
    std::function<void()> postDrawFunc;
};

namespace Ship::Enhancements::PauseMenu {
std::vector<std::add_pointer_t<SubscreenOpts()>>* GetSubscreens();
bool OrderSubscreens();
bool SwapSubscreen(int pos, std::add_pointer_t<SubscreenOpts()> screen);
bool AddSubscreen(std::add_pointer_t<SubscreenOpts()> screenFunc);
bool RemoveSubscreen(std::add_pointer_t<SubscreenOpts()> screenFunc);
} // namespace Ship::Enhancements::PauseMenu
