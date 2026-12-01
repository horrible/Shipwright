#include <memory>
#include <set>
#include <string>
#include <optional>
#include <unordered_map>
#include <vector>

#include "ClientModelLoader.h"
#include "soh/Enhancements/nametag.h"
#include "soh/ObjectExtension/ObjectExtension.h"
#include "soh/Enhancements/mod_menu.h"

#include <ship/Context.h>
#include <ship/resource/ResourceLoader.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/FolderArchive.h>
#include <ship/resource/archive/O2rArchive.h>
#ifdef INCLUDE_MPQ_SUPPORT
#include <ship/resource/archive/OtrArchive.h>
#endif
#include <ship/utils/StrHash64.h>
#include <ship/utils/StringHelper.h>

std::optional<uint64_t> OrderReferencesRecursively(const uint64_t& crchash, const std::string& filename,
                                                   std::unordered_map<uint64_t, std::string>& unorderedReferences,
                                                   std::vector<std::string>& orderedReferences,
                                                   std::set<std::string>& included,
                                                   const std::shared_ptr<Ship::Archive>& root);

std::vector<AnchorClientModel> clientMods;

void PopulateClientModelList(std::filesystem::directory_entry p) {
    clientMods.clear();
    clientMods.push_back(AnchorClientModel{ "Default", "objects/object_link_boy/gLinkAdultSkel",
                                            "objects/object_link_child/gLinkChildSkel" });

    // find all mods in the given directory
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(p)) {
        std::string modName;
        std::string anchorPath;
        bool validAnchor = false;
        std::shared_ptr<Ship::Archive> archive = nullptr;

        if ((entry.is_directory() ||
             (entry.is_regular_file() && IsValidExtension(entry.path().extension().generic_string())))) {

            std::string extension = entry.path().extension().generic_string();

            if (entry.is_directory()) {
                archive = std::make_shared<Ship::FolderArchive>(entry.path().generic_string());
                modName = entry.path().filename().generic_string();
            } else if (entry.is_regular_file()) {
                if (StringHelper::IEquals(extension, ".o2r")) {
                    archive = std::make_shared<Ship::O2rArchive>(entry.path().generic_string());
                    modName = entry.path().stem().generic_string();
#ifdef INCLUDE_MPQ_SUPPORT
                } else if (StringHelper::IEquals(extension, ".otr")) {
                    archive = std::make_shared<Ship::OtrArchive>(entry.path().generic_string());
                    modName = entry.path().stem().generic_string();
#endif
                }
            }

            // there are certainly better checks, but this was simple.
            if ((archive != nullptr) && archive->Open()) {
                std::shared_ptr<Ship::File> adultPath = archive->LoadFile("alt/objects/object_link_boy/gLinkAdultSkel");
                std::shared_ptr<Ship::File> childPath =
                    archive->LoadFile("alt/objects/object_link_child/gLinkChildSkel");
                if (adultPath != nullptr || childPath != nullptr) {
                    anchorPath = p.path().generic_string() + '/' + modName;
                    validAnchor = true;
                }
            }
            if (validAnchor) {
                std::string modPrefix = Ship::IResource::gAltAssetPrefix + modName + '/';
                std::vector<std::string> orderedReferences;
                std::unordered_map<uint64_t, std::string> unorderedReferences = *archive->ListFiles();
                unorderedReferences.erase(CRC64(""));
                uint64_t numFiles = unorderedReferences.size();

                clientMods.push_back(AnchorClientModel{ modName, modPrefix + "objects/object_link_boy/gLinkAdultSkel",
                                                        modPrefix + "objects/object_link_child/gLinkChildSkel" });

                std::set<std::string> included;

                // assuming everything goes correctly with this search, the outer while should only loop once.
                // i haven't done enough testing to check if i messed something up enough for that to not be the case
                // after this has been better tested, it should be removable without issue.
                while ((orderedReferences.size() < numFiles) && (unorderedReferences.size() != 0)) {
                    std::set<uint64_t> hash2trash;

                    for (auto const& [hash, filename] : unorderedReferences) {
                        std::optional<uint64_t> finishedHash = OrderReferencesRecursively(
                            hash, filename, unorderedReferences, orderedReferences, included, archive);
                        if (finishedHash.has_value()) {
                            hash2trash.emplace(finishedHash.value());
                        }
                    }
                    for (uint64_t hash : hash2trash) {
                        unorderedReferences.erase(hash);
                    }
                }

                // since we put in the effort to traverse the full skeleton(s) first, this *should*
                // correctly add resources before adding any resources that would depend on them
                for (std::string filename : orderedReferences) {
                    std::string anchorLoc =
                        modPrefix + (filename.rfind("alt/", 0) != std::string::npos ? filename.substr(4) : filename);
                    std::shared_ptr<Ship::File> data = archive->LoadFile(filename);
                    std::string dataStr;
                    dataStr.assign(data->Buffer->begin(), data->Buffer->end());

                    // update references with the new prefix in-memory before loading/caching them
                    size_t end = -1;
                    for (size_t start = dataStr.find("\"objects/"); start != std::string::npos;
                         start = dataStr.find("\"objects/", end + 1)) {
                        end = dataStr.find('"', start + 1);
                        if (included.count(Ship::IResource::gAltAssetPrefix +
                                           dataStr.substr(start + 1, end - start - 1)) > 0) {
                            dataStr.insert(start + 1, modPrefix);
                            end += modPrefix.size();
                        }
                    }

                    data->Buffer->assign(dataStr.begin(), dataStr.end());

                    std::shared_ptr<Ship::IResource> resource =
                        Ship::Context::GetRawInstance()->GetResourceManager()->GetResourceLoader()->LoadResource(
                            anchorLoc, data);
                    Ship::Context::GetRawInstance()->GetResourceManager()->CacheExternalResource(anchorLoc, resource);
                }
            }
        }
        if (archive != nullptr) {
            archive->Close();
        }
    }
}

std::optional<uint64_t> OrderReferencesRecursively(const uint64_t& crchash, const std::string& filename,
                                                   std::unordered_map<uint64_t, std::string>& unorderedReferences,
                                                   std::vector<std::string>& orderedReferences,
                                                   std::set<std::string>& included,
                                                   const std::shared_ptr<Ship::Archive>& root) {

    // file already checked for references, no need to recheck
    // this shouldn't happen, but if i fucked up elsewhere, it will. so :shrug:
    // this can also likely be removed once this has been better tested.
    if (included.count(filename) > 0) {
        return crchash;
    }

    std::shared_ptr<Ship::File> data = root->LoadFile(filename);
    std::string dataStr;
    uint64_t totalChildren = 0;
    uint64_t finishedChildren = 0;

    if (data == nullptr) {
        return crchash;
    } else {
        dataStr.assign(data->Buffer->begin(), data->Buffer->end());
        // extremely shitty check for xml, but should filter out non-skeleton files
        auto tagOpen = dataStr.find('<');
        if (tagOpen == std::string::npos || tagOpen != dataStr.find_first_not_of(" \t\n\r")) {
            orderedReferences.insert(orderedReferences.begin(), filename);
            included.insert(filename);
            return crchash;
        }
    }

    size_t end = -1;
    for (size_t start = dataStr.find("objects/"); start != std::string::npos;
         start = dataStr.find("objects/", end + 1)) {
        end = dataStr.find('"', start + 1);
        std::string child = dataStr.substr(start, end - start);
        totalChildren++;

        // can skip reference if the file for it has already been checked
        if (included.count(child) == 0 && included.count(Ship::IResource::gAltAssetPrefix + child) == 0) {
            uint64_t hash1 = CRC64(child.c_str());
            uint64_t hash2 = CRC64((Ship::IResource::gAltAssetPrefix + child).c_str());

            if (unorderedReferences.count(hash1) == 0 && unorderedReferences.count(hash2) == 0) {
                finishedChildren++;
            } else {
                std::optional<uint64_t> fullyReferencedHash =
                    OrderReferencesRecursively(hash1, Ship::IResource::gAltAssetPrefix + child, unorderedReferences,
                                               orderedReferences, included, root);
                if (fullyReferencedHash.has_value()) {
                    finishedChildren++;
                }
            }
        } else {
            finishedChildren++;
        }
    }

    if (totalChildren == finishedChildren) {
        orderedReferences.insert(orderedReferences.end(), filename);
        included.insert(filename);
        return crchash;
    }

    return std::nullopt;
}
