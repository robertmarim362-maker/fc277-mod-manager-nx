#pragma once

#include "json_parser.hpp"

#include <string>

namespace patch_exporter {

bool validTitleId(const std::string& titleId);
bool validatePatch(const json_parser::Value& patch, std::string& error);
bool exportPatchFiles(const json_parser::Value& patch,
                      const std::string& titleId,
                      std::string& error);
bool deactivatePatchFiles(const std::string& titleId, std::string& error);
bool cleanAllInjectedMods(const std::string& titleId, bool clearSavedPatches,
                          std::string& error);
std::string getRomfsDirectory(const std::string& titleId);

}  // namespace patch_exporter
