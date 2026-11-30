
#include <unordered_set>
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/OTRGlobals.h"
#include "soh/Enhancements/kaleido.h"
#include "soh/cvar_prefixes.h"
#include "soh/ShipInit.hpp"
#include "ChangeSubScreen.h"
#include "SubScreenKaleidoHelp.h"
#include "libultraship/bridge/consolevariablebridge.h"

extern "C" {
#include "src/overlays/misc/ovl_kaleido_scope/z_kaleido_scope.h"
extern PlayState* gPlayState;
extern SaveContext gSaveContext;
}

const std::unordered_set<s16> dungeonMaps{
    SCENE_DEKU_TREE,          SCENE_DODONGOS_CAVERN,    SCENE_JABU_JABU,        SCENE_FOREST_TEMPLE,
    SCENE_FIRE_TEMPLE,        SCENE_WATER_TEMPLE,       SCENE_SPIRIT_TEMPLE,    SCENE_SHADOW_TEMPLE,
    SCENE_BOTTOM_OF_THE_WELL, SCENE_ICE_CAVERN,         SCENE_DEKU_TREE_BOSS,   SCENE_DODONGOS_CAVERN_BOSS,
    SCENE_JABU_JABU_BOSS,     SCENE_FOREST_TEMPLE_BOSS, SCENE_FIRE_TEMPLE_BOSS, SCENE_WATER_TEMPLE_BOSS,
    SCENE_SPIRIT_TEMPLE_BOSS, SCENE_SHADOW_TEMPLE_BOSS
};

#define CVAR_SUBSCREEN_NAME CVAR_ENHANCEMENT("EnableReplaceSubscreen")
#define CVAR_SUBSCREEN_ACTIVE (bool)CVarGetInteger(CVAR_SUBSCREEN_NAME, 0)

#define CVAR_SUBSCREEN_TRACKER_MISC_NAME CVAR_RANDOMIZER_ENHANCEMENT("EnableMiscItemTrackerSubscreen")
#define CVAR_SUBSCREEN_TRACKER_MISC_ACTIVE (bool)CVarGetInteger(CVAR_SUBSCREEN_TRACKER_MISC_NAME, 0)

SubscreenOpts ItemSubscreenOpts() { // PAUSE_ITEM 0 - Item Subscreen
    if (gPlayState == nullptr) {
        return SubscreenOpts{ "Item" };
    }
    return SubscreenOpts{
        "Item",
        AssumeGlobal(KaleidoScope_DrawItemSelect),
        (void*)sScreenTransitionTexs[PAUSE_ITEM][gSaveContext.language],
        gPlayState->pauseCtx.itemPageVtx,
        (void**)sSelectItemTexs[gSaveContext.language],
        false,
        PAUSE_ITEM,
        false
        // item screen draws its own cursor
    };
}

SubscreenOpts MapSubscreenOpts() { // PAUSE_MAP
    if (gPlayState == nullptr) {
        return SubscreenOpts{ "Map" };
    }
    return SubscreenOpts{ "Map",
                          AssumeGlobal(dungeonMaps.count(gPlayState->sceneNum) > 0 ? KaleidoScope_DrawDungeonMap
                                                                                   : KaleidoScope_DrawWorldMap),
                          (void*)sScreenTransitionTexs[PAUSE_MAP][gSaveContext.language],
                          gPlayState->pauseCtx.mapPageVtx,
                          (void**)sMapTexs[gSaveContext.language],
                          dungeonMaps.count(gPlayState->sceneNum) > 0,
                          PAUSE_MAP,
                          false,
                          (bool)((dungeonMaps.count(gPlayState->sceneNum) > 0) &&
                                 CHECK_DUNGEON_ITEM(DUNGEON_COMPASS, gSaveContext.mapIndex)),
                          AssumeGlobal(PauseMapMark_Draw) };
}

SubscreenOpts QuestSubscreenOpts() { // PAUSE_QUEST
    if (gPlayState == nullptr) {
        return SubscreenOpts{ "Quest" };
    }
    return SubscreenOpts{ "Quest",
                          AssumeGlobal(KaleidoScope_DrawQuestStatus),
                          (void*)sScreenTransitionTexs[PAUSE_QUEST][gSaveContext.language],
                          gPlayState->pauseCtx.questPageVtx,
                          (void**)sQuestStatusTexs[gSaveContext.language],
                          true,
                          PAUSE_QUEST,
                          G_TF_BILERP };
}

// not technically vanilla but /shrug close enough
// normally set to show in place of PAUSE_QUEST when randoQuestMode is set
SubscreenOpts MiscCollectiblesSubscreenOpts() { // PAUSE_QUEST
    if (gPlayState == nullptr) {
        return SubscreenOpts{ "Misc Collectibles" };
    }
    return SubscreenOpts{ "Misc Collectibles",
                          AssumeGlobal(RandoKaleido_DrawMiscCollectibles),
                          (void*)sScreenTransitionTexs[PAUSE_QUEST][gSaveContext.language],
                          gPlayState->pauseCtx.saveVtx,
                          (void**)sGameOverTexs,
                          false,
                          PAUSE_QUEST,
                          G_TF_BILERP,
                          true,
                          AssumeGlobal(OTRGlobals::Instance->gRandoContext->GetKaleido()->Update) };
}

SubscreenOpts EquipSubscreenOpts() { // PAUSE_EQUIP
    if (gPlayState == nullptr) {
        return SubscreenOpts{ "Equipment" };
    }
    return SubscreenOpts{ "Equipment",
                          AssumeGlobal(KaleidoScope_DrawEquipment),
                          (void*)sScreenTransitionTexs[PAUSE_EQUIP][gSaveContext.language],
                          gPlayState->pauseCtx.equipPageVtx,
                          (void**)sEquipmentTexs[gSaveContext.language],
                          true,
                          PAUSE_EQUIP,
                          false };
}

void EnableVanillaSubscreens() {
    if (CVAR_SUBSCREEN_ACTIVE) {
        Ship::Enhancements::PauseMenu::AddSubscreen(MapSubscreenOpts);
        Ship::Enhancements::PauseMenu::AddSubscreen(QuestSubscreenOpts);
        Ship::Enhancements::PauseMenu::AddSubscreen(EquipSubscreenOpts);
        Ship::Enhancements::PauseMenu::AddSubscreen(ItemSubscreenOpts);
        if ((gPlayState == nullptr || IS_RANDO) && CVAR_SUBSCREEN_TRACKER_MISC_ACTIVE) {
            Ship::Enhancements::PauseMenu::AddSubscreen(MiscCollectiblesSubscreenOpts);
        } else if (!CVAR_SUBSCREEN_TRACKER_MISC_ACTIVE) {
            Ship::Enhancements::PauseMenu::RemoveSubscreen(MiscCollectiblesSubscreenOpts);
        }
    } else {
        Ship::Enhancements::PauseMenu::RemoveSubscreen(MapSubscreenOpts);
        Ship::Enhancements::PauseMenu::RemoveSubscreen(QuestSubscreenOpts);
        Ship::Enhancements::PauseMenu::RemoveSubscreen(EquipSubscreenOpts);
        Ship::Enhancements::PauseMenu::RemoveSubscreen(ItemSubscreenOpts);
        Ship::Enhancements::PauseMenu::RemoveSubscreen(MiscCollectiblesSubscreenOpts);
    }
    Ship::Enhancements::PauseMenu::OrderSubscreens();
}

void RegisterVanillaSubscreens() {
    EnableVanillaSubscreens();

    COND_HOOK(OnLoadFile, CVAR_SUBSCREEN_ACTIVE, [](int32_t) { EnableVanillaSubscreens(); });
}

static RegisterShipInitFunc registerVanillaSubscreens(RegisterVanillaSubscreens,
                                                      { CVAR_SUBSCREEN_NAME, CVAR_SUBSCREEN_TRACKER_MISC_NAME });
