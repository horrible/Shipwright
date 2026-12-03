#pragma once

#include <filesystem>
#include "z64player.h"


void PopulateClientModelList(std::filesystem::directory_entry p);

struct AnchorClientModelDetails {
    std::string skel;
    Gfx** handLeftDLists[PLAYER_MODELTYPE_MAX];
    Gfx** handRightDLists[PLAYER_MODELTYPE_MAX];
    std::string eyeTex[PLAYER_MODELTYPE_MAX];
    std::string mouthTex[PLAYER_MODELTYPE_MAX];
};

struct AnchorClientModel {
    std::string name;
    AnchorClientModelDetails adult;
    AnchorClientModelDetails child;
};

extern std::vector<AnchorClientModel> clientMods;
