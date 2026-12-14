#include "patch_exporter.hpp"

#include <cassert>
#include <iostream>
#include <utility>

int main() {
    using json_parser::Value;

    Value::Object player;
    player["id"] = 123;
    player["name"] = "Example Player";
    player["overall"] = 82;
    player["potential"] = 88;
    player["position"] = "CM";
    player["age"] = 20;
    player["nationality"] = "Brazil";
    player["team_id"] = 1;

    Value::Object localeEdit;
    localeEdit["key"] = "TEAM_EXAMPLE";
    localeEdit["value"] = "Example Club";

    Value::Object patch;
    patch["patch_name"] = "Test Patch";
    patch["summary"] = "Exporter validation fixture";
    patch["players"] = Value::Array{Value(player)};
    patch["transfers"] = Value::Array{Value::Object{}};
    patch["teams"] = Value::Array{Value::Object{}};
    patch["locale_edits"] = Value::Array{Value(localeEdit)};
    const Value validPatch(std::move(patch));

    assert(patch_exporter::validTitleId("0100000000000000"));
    assert(patch_exporter::validTitleId("01000000000000af"));
    assert(!patch_exporter::validTitleId("../000000000000"));
    assert(patch_exporter::getRomfsDirectory("01000000000000af") ==
           "sdmc:/atmosphere/contents/01000000000000AF/romfs");

    std::string error;
    assert(!patch_exporter::cleanAllInjectedMods("../000000000000", false,
                                                  error));
    assert(patch_exporter::validatePatch(validPatch, error));

    Value invalidPatch = validPatch;
    invalidPatch["players"].asArray()[0]["overall"] = 120;
    assert(!patch_exporter::validatePatch(invalidPatch, error));
    std::cout << "Patch exporter validation tests passed\n";
}
