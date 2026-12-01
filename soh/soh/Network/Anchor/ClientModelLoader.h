#pragma once


#include <filesystem>

void PopulateClientModelList(std::filesystem::directory_entry p);

struct AnchorClientModel {
    std::string name;
    std::string adultSkel;
    std::string childSkel;
};

extern std::vector<AnchorClientModel> clientMods;
