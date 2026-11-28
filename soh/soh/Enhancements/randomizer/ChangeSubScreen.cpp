#include "libultraship/bridge/consolevariablebridge.h"
#include "ship/Context.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/kaleido.h"
#include "soh/cvar_prefixes.h"
#include "soh/frame_interpolation.h"
#include "soh/ShipInit.hpp"
#include "SubScreenKaleidoHelp.h"
#include "ChangeSubScreen.h"
#include "soh/config/ConfigUpdaters.h"
#include "soh/Enhancements/FileSelectEnhancements.h"
#include <soh/OTRGlobals.h>
#include "soh/Enhancements/randomizer/SeedContext.h"
#include <ship/Context.h>
#include <soh/ResourceManagerHelpers.h>
#include "soh/SohGui/SohMenu.h"
#include "soh/SohGui/SohGui.hpp"
#include "soh/SohGui/UIWidgets.hpp"
#include <algorithm>

extern "C" {
#include "src/overlays/misc/ovl_kaleido_scope/z_kaleido_scope.h"
extern "C" Gfx* KaleidoScope_DrawPageSections(Gfx* gfx, Vtx* vertices, void** textures);
extern "C" void KaleidoScope_UpdateNamePanel(PlayState* play);
extern PlayState* gPlayState;
extern SaveContext gSaveContext;
}

#define CVAR_SUBSCREEN_NAME CVAR_ENHANCEMENT("EnableReplaceSubscreen")
#define CVAR_SUBSCREEN_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_NAME, 0)
/*
#define CVAR_SUBSCREEN_TRACKER_ITEM CVAR_RANDOMIZER_ENHANCEMENT("EnableItemTrackerSubscreen")
#define CVAR_SUBSCREEN_TRACKER_ITEM_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_TRACKER_ITEM, 0)

#define CVAR_SUBSCREEN_TRACKER_ENTRANCE_NAME CVAR_RANDOMIZER_ENHANCEMENT("EnableEntranceTrackerSubscreen")
#define CVAR_SUBSCREEN_TRACKER_ENTRANCE_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_TRACKER_ENTRANCE_NAME, 0)

#define CVAR_SUBSCREEN_TRACKER_CHECK_NAME CVAR_RANDOMIZER_ENHANCEMENT("EnableCheckTrackerSubscreen")
#define CVAR_SUBSCREEN_TRACKER_CHECK_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_TRACKER_CHECK_NAME, 0)

#define CVAR_SUBSCREEN_TRACKER_HINT_NAME CVAR_RANDOMIZER_ENHANCEMENT("EnableHintTrackerSubscreen")
#define CVAR_SUBSCREEN_TRACKER_HINT_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_TRACKER_HINT_NAME, 0)

#define CVAR_SUBSCREEN_TRACKER_SPOILER_NAME CVAR_RANDOMIZER_ENHANCEMENT("EnableSpoilerLogSubscreen")
#define CVAR_SUBSCREEN_TRACKER_SPOILER_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_TRACKER_SPOILER_NAME, 0)

#define CVAR_SUBSCREEN_TRACKER_LEGACY_NAME CVAR_RANDOMIZER_ENHANCEMENT("EnableMiscCollectiblesSubscreen")
#define CVAR_SUBSCREEN_TRACKER_LEGACY_ACTIVE (bool) CVarGetInteger(CVAR_SUBSCREEN_TRACKER_LEGACY_NAME, 0) */

static SubscreenOpts activeSubscreens[4];
static std::vector<std::add_pointer_t<SubscreenOpts()>> screens; //this code assumes that screens.size() will be 4 at a minimum, so if you change it to be less, keep that in mind.
static s32 activeIndex; //index = screen index, vanilla starts on PAUSE_EQUIP (page 3)
static u16 activePage; //page = 0-3 active face saved from previous frame

namespace Ship::Enhancements::PauseMenu {

    std::vector<std::add_pointer_t<SubscreenOpts()>>* GetSubscreens() {
        return &screens;
    }

    bool OrderSubscreens() {
        auto config = Ship::Context::GetRawInstance()->GetConfig()->GetNestedJson();
        if (config.find("Subscreens") == config.end() || !config.at("Subscreens").is_array()) {
            return false;
        } else {
            std::vector<std::string> screenOrder = config.at("Subscreens");
            s32 offset = 0;
            for (int i = 0; i < screenOrder.size(); i++) {
                bool absent = true;
                for (std::add_pointer_t<SubscreenOpts()> screen : screens) {
                    if (screen().name == screenOrder.at(i)) {
                        SwapSubscreen(i + offset, screen);
                        absent = false;
                        break;
                    }
                }
                offset-=absent;
            }
            return (offset * -1) != screenOrder.size();
        }
    }

    bool SwapSubscreen(int pos, std::add_pointer_t<SubscreenOpts()> screen) {
        auto index = std::find(screens.begin(), screens.end(), screen);
        if (index != screens.end()) {
            iter_swap(screens.begin() + pos, index);
            return true;
        }
        return false;
    }

    bool AddSubscreen(std::add_pointer_t<SubscreenOpts()> screen) {
        auto index = std::find(screens.begin(), screens.end(), screen);
        if (index == screens.end()) {
            screens.emplace_back(screen);
            return true;
        }
        return false;
    }

    bool RemoveSubscreen(std::add_pointer_t<SubscreenOpts()> screen) {
        auto index = std::find(screens.begin(), screens.end(), screen);
        if (index != screens.end()) {
            screens.erase(index);
            return true;
        }
        return false;
    }
}

void DrawSubscreenAtPage (u16 drawPage, SubscreenOpts opts) {
        PauseContext* pauseCtx = &gPlayState->pauseCtx;
        OPEN_DISPS(gPlayState->state.gfxCtx);
        gDPPipeSync(OVERLAY_DISP++);
        if (opts.textureFilter) {
            // needed on PAUSE_QUEST, which sets G_TF_BILERP
            gDPSetTextureFilter(POLY_OPA_DISP++, opts.textureFilter);
        }
       //PAUSE_ITEM draws with OVERLAY_DISP++ instead when not the active index, but doesn't look like it needs to
        gDPSetCombineMode(POLY_OPA_DISP++, G_CC_MODULATEIA, G_CC_MODULATEIA);
        //switch which face of the pause menu cube (yes, it's a cube) we're drawing on based on the index supplied
        switch (drawPage) {
            case PAUSE_ITEM:
                //translations all stolen verbatim from KaleidoScope_DrawPageSections, check there directly below the hook
                Matrix_Translate(0.0f, (f32)WREG(2) / 100.0f, -(f32)WREG(3) / 100.0f, MTXMODE_NEW);
                Matrix_Scale(0.78f, 0.78f, 0.78f, MTXMODE_APPLY);
                Matrix_RotateX(-pauseCtx->unk_1F4 / 100.0f, MTXMODE_APPLY);
                break;
            case PAUSE_MAP:
                Matrix_Translate((f32)WREG(3) / 100.0f, (f32)WREG(2) / 100.0f, 0.0f, MTXMODE_NEW);
                Matrix_Scale(0.78f, 0.78f, 0.78f, MTXMODE_APPLY);
                Matrix_RotateZ(-pauseCtx->unk_1FC / 100.0f, MTXMODE_APPLY);
                Matrix_RotateY(-1.57f, MTXMODE_APPLY);
                break;
            case PAUSE_QUEST:
                Matrix_Translate(0.0f, (f32)WREG(2) / 100.0f, (f32)WREG(3) / 100.0f, MTXMODE_NEW);
                Matrix_Scale(0.78f, 0.78f, 0.78f, MTXMODE_APPLY);
                Matrix_RotateX(pauseCtx->unk_200 / 100.0f, MTXMODE_APPLY);
                Matrix_RotateY(3.14f, MTXMODE_APPLY);
                break;
            case PAUSE_EQUIP:
                Matrix_Translate(-(f32)WREG(3) / 100.0f, (f32)WREG(2) / 100.0f, 0.0f, MTXMODE_NEW);
                Matrix_Scale(0.78f, 0.78f, 0.78f, MTXMODE_APPLY);
                Matrix_RotateZ(pauseCtx->unk_1F8 / 100.0f, MTXMODE_APPLY);
                Matrix_RotateY(1.57f, MTXMODE_APPLY);
                break;
        }
        gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(gPlayState->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        POLY_OPA_DISP = KaleidoScope_DrawPageSections(POLY_OPA_DISP, opts.bgVtx.value_or(gPlayState->pauseCtx.saveVtx), opts.titleTex.value_or((void **) sGameOverTexs));

        //for vanilla screens, override pageIndex to have functions display correctly
        u16 displayedPage = pauseCtx->pageIndex;
        if (opts.vanillaIndex <= 3) {
            pauseCtx->pageIndex = (pauseCtx->pageIndex + 4 - drawPage + opts.vanillaIndex) % 4;
        }
        opts.drawPageFunc();
        //item draws its own cursor, so instead we'll draw one conditionally
        //draw cursor when page visible & not on Z/L or R
        if (opts.drawCursor && (pauseCtx->cursorSpecialPos == 0) && (displayedPage == drawPage)) {
            KaleidoScope_DrawCursor(gPlayState, pauseCtx->pageIndex);
        }
        //some vanilla functions need a second function call for cursor or compass functions
        if (opts.runPostDraw) {
            Gfx_SetupDL_42Opa(gPlayState->state.gfxCtx);
            gDPSetCombineMode(POLY_OPA_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
            opts.postDrawFunc();
        }
        if (opts.vanillaIndex <= 3) {
            pauseCtx->pageIndex = displayedPage;
        }
        activeSubscreens[drawPage] = opts;

        CLOSE_DISPS(gPlayState->state.gfxCtx);
}

void RegisterChangeSubscreen() {

    COND_HOOK(OnLoadFile, CVAR_SUBSCREEN_ACTIVE, [](int32_t) {
        activeIndex = 3;
        activePage = 3;
        Ship::Enhancements::PauseMenu::OrderSubscreens();
    });

    COND_VB_SHOULD(VB_CHANGE_SUBSCREEN, CVAR_SUBSCREEN_ACTIVE, {
        if (screens.size() < 4) {
            return;
        }
        u16 pageIndex = *va_arg(args, u16*);
        *should = true;
        PauseContext* pauseCtx = &gPlayState->pauseCtx;
        static bool isIncrement; //needs to persist across neutral frames

        //check for increment/decrement - will only occur when a page was just swapped
        if (pageIndex == activePage + 1 || (pageIndex == 0 && activePage == 3)) {
            if (activeIndex < screens.size() - 1) {
                activeIndex++;
            } else {
                activeIndex = 0;
            }
            isIncrement = true;
            activePage = pageIndex;
        } else if (pageIndex == activePage - 1 || (pageIndex == 3 && activePage == 0)) {
            if (activeIndex > 0) {
                activeIndex--;
            } else {
                activeIndex = (s32) screens.size() - 1;
            }
            isIncrement = false;
            activePage = pageIndex;
        }

        //vanilla draws the active screen last, probably due to the item screen embedded cursor
        u16 next = (pageIndex + 1) % 4;
        u16 prev = (pageIndex + 3) % 4;
        u16 off =  (pageIndex + 2) % 4;

        DrawSubscreenAtPage(prev, screens.at(activeIndex > 0 ? activeIndex - 1 : (s32) (screens.size() - 1))());
        DrawSubscreenAtPage(next, screens.at(activeIndex < screens.size() - 1 ? activeIndex + 1 : 0)());
        if (isIncrement) {
            DrawSubscreenAtPage(off, screens.at((activeIndex + 2) % screens.size())());
        } else {
            DrawSubscreenAtPage(off, screens.at((activeIndex + screens.size() - 2) % screens.size())());
        }
        DrawSubscreenAtPage(pageIndex, screens.at(activeIndex)());

    });

    //covers KaleidoScope_DrawInfoPanel and KaleidoScope_UpdateNamePanel.
    //this is responsible for the name panel, L & R button icons (and cursor on those as well i think?)
    COND_VB_SHOULD(VB_CHANGE_SUBSCREEN_INFO_PANEL, CVAR_SUBSCREEN_ACTIVE, {

        if (gPlayState->pauseCtx.pageIndex != activeSubscreens[gPlayState->pauseCtx.pageIndex].vanillaIndex) {
            *should = true;
            void (*drawPanelFunc)(PlayState*) = va_arg(args, std::add_pointer_t<void(PlayState*)>);
            //retain vanilla functionality for vanilla screens
            if (activeSubscreens[gPlayState->pauseCtx.pageIndex].vanillaIndex <= 3) {
                u16 displayedIndex = gPlayState->pauseCtx.pageIndex;
                gPlayState->pauseCtx.pageIndex = activeSubscreens[displayedIndex].vanillaIndex;
                drawPanelFunc(gPlayState);
                gPlayState->pauseCtx.pageIndex = displayedIndex;
            } else {
                //okay NOW do custom subscreen updates
            }

        }
    });

    //`should` nested within VB_CHANGE_SUBSCREEN_NAME_PANEL, use activePage directly
    COND_VB_SHOULD(VB_CHANGE_SUBSCREEN_INFO_LABEL_TEX, CVAR_SUBSCREEN_ACTIVE, {
        Gfx** gfx = va_arg(args, Gfx**);
        s16 cursorPos = gPlayState->pauseCtx.cursorSpecialPos;
        if (cursorPos == PAUSE_CURSOR_PAGE_LEFT) {
            *should = true;
            *gfx = KaleidoScope_QuadTextureIA8(*gfx, activeSubscreens[(activePage + 3) % 4].nameTex, 128, 16, 0);
        } else if (cursorPos == PAUSE_CURSOR_PAGE_RIGHT) {
            *should = true;
            *gfx = KaleidoScope_QuadTextureIA8(*gfx, activeSubscreens[(activePage + 1) % 4].nameTex, 128, 16, 0);
        }
    });

    COND_VB_SHOULD(VB_SHOULD_DIM_BUTTON, CVAR_SUBSCREEN_ACTIVE, {
        PauseContext* pauseCtx = &gPlayState->pauseCtx;
        *should = false;
        //vanilla, dim based on index
        if (activeSubscreens[pauseCtx->pageIndex].vanillaIndex < 4) {
            switch (activeSubscreens[pauseCtx->pageIndex].vanillaIndex) {
                case PAUSE_ITEM:
                case PAUSE_EQUIP:
                    //cbtn
                    gSaveContext.buttonStatus[1] = BTN_ENABLED;
                    gSaveContext.buttonStatus[2] = BTN_ENABLED;
                    gSaveContext.buttonStatus[3] = BTN_ENABLED;
                    //dpad
                    gSaveContext.buttonStatus[5] = BTN_ENABLED;
                    gSaveContext.buttonStatus[6] = BTN_ENABLED;
                    gSaveContext.buttonStatus[7] = BTN_ENABLED;
                    gSaveContext.buttonStatus[8] = BTN_ENABLED;
                    break;
                case PAUSE_QUEST:
                case PAUSE_MAP:
                    //cbtn
                    gSaveContext.buttonStatus[1] = BTN_DISABLED;
                    gSaveContext.buttonStatus[2] = BTN_DISABLED;
                    gSaveContext.buttonStatus[3] = BTN_DISABLED;
                    //dpad
                    gSaveContext.buttonStatus[5] = BTN_DISABLED;
                    gSaveContext.buttonStatus[6] = BTN_DISABLED;
                    gSaveContext.buttonStatus[7] = BTN_DISABLED;
                    gSaveContext.buttonStatus[8] = BTN_DISABLED;
                    break;
                default:
                    break;
            }
        } else {
            //do custom subscreen button dimming here
        }
    });
}

static RegisterShipInitFunc registerChangeSubscreen(RegisterChangeSubscreen, { CVAR_SUBSCREEN_NAME });
