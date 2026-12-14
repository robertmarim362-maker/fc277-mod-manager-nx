#include <switch.h>

#include "json_parser.hpp"
#include "patch_exporter.hpp"
#include "ui.hpp"
#include "ui_sound.hpp"
#include "web_config.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cctype>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <utility>
#include <vector>
#include <SDL.h>
#include <unistd.h>

namespace {

using json_parser::Value;

const std::string kAppDirectory = "sdmc:/switch/FC27-Gemini-Patcher";
const std::string kConfigPath = kAppDirectory + "/config.json";
const std::string kPatchDirectory = kAppDirectory + "/patches";
const std::string kLastPatchPath = kAppDirectory + "/last_patch.json";
const std::string kCaBundlePath = kAppDirectory + "/cacert.pem";
const std::string kDefaultApiKey = "COLE_SUA_API_KEY_AQUI";
const std::string kDefaultTitleId = "0100000000000000";
const std::string kDefaultModel = "gemini-2.5-flash";
const char* kGeminiBaseUrl =
    "https://generativelanguage.googleapis.com/v1beta/models/";

constexpr char kGoogleTrustRootsPem[] = R"FC27CERT(-----BEGIN CERTIFICATE-----
MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw
CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU
MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw
MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp
Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA
A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo
27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w
Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw
TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl
qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH
szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8
Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk
MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92
wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p
aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN
VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID
AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E
FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb
C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe
QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy
h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4
7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J
ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef
MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/
Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT
6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ
0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm
2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb
bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi
QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR
HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D
9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8
p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD
-----END CERTIFICATE-----
)FC27CERT";

struct AppConfig {
    std::string apiKey = kDefaultApiKey;
    std::string titleId = kDefaultTitleId;
    std::string model = kDefaultModel;
    std::string detectedGameName;
    bool soundEnabled = true;
};

struct InstalledGame {
    std::string name;
    std::string titleId;
};

struct HttpResponse {
    std::string body;
    bool allocationFailed = false;
    bool tooLarge = false;
};

constexpr std::size_t kMaxResponseBytes = 2 * 1024 * 1024;

const Value* getMember(const Value& object, const std::string& key) {
    return object.find(key);
}

std::string getString(const Value& object, const std::string& key,
                      const std::string& fallback = "") {
    const Value* value = getMember(object, key);
    return value != nullptr && value->isString() ? value->asString() : fallback;
}

bool makeDirectories(const std::string& path) {
    std::string current;
    std::size_t start = 0;
    while (start < path.size()) {
        const std::size_t end = path.find('/', start);
        const std::string segment =
            path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!segment.empty()) {
            if (!current.empty()) {
                current += '/';
            }
            current += segment;
            if (current != "sdmc:" &&
                mkdir(current.c_str(), 0777) != 0 && errno != EEXIST) {
                return false;
            }
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return true;
}

bool writeTextFile(const std::string& path, const std::string& contents) {
    std::ofstream output(path.c_str(), std::ios::binary);
    if (!output) {
        return false;
    }
    output << contents;
    output.flush();
    return output.good();
}

bool ensureCaBundle(std::string& error) {
    struct stat status {};
    if (stat(kCaBundlePath.c_str(), &status) == 0) {
        if (S_ISREG(status.st_mode)) {
            return true;
        }
        error = "cacert.pem existe, mas nao e um arquivo regular.";
        return false;
    }
    if (errno != ENOENT) {
        error = "Nao foi possivel verificar cacert.pem no SD.";
        return false;
    }

    const int file = open(kCaBundlePath.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (file < 0) {
        if (errno == EEXIST && stat(kCaBundlePath.c_str(), &status) == 0 &&
            S_ISREG(status.st_mode)) {
            return true;
        }
        error = "Nao foi possivel criar cacert.pem no SD.";
        return false;
    }

    std::size_t written = 0;
    const std::size_t length = sizeof(kGoogleTrustRootsPem) - 1;
    while (written < length) {
        const ssize_t result = write(file, kGoogleTrustRootsPem + written,
                                     length - written);
        if (result < 0 && errno == EINTR) {
            continue;
        }
        if (result <= 0) {
            close(file);
            std::remove(kCaBundlePath.c_str());
            error = "Falha ao gravar os certificados raiz em cacert.pem.";
            return false;
        }
        written += static_cast<std::size_t>(result);
    }
    if (close(file) != 0) {
        std::remove(kCaBundlePath.c_str());
        error = "Falha ao fechar cacert.pem depois da gravacao.";
        return false;
    }
    return true;
}

bool readTextFile(const std::string& path, std::string& contents) {
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input) {
        return false;
    }
    contents.assign(std::istreambuf_iterator<char>(input),
                    std::istreambuf_iterator<char>());
    return !input.bad();
}

bool writeJsonFile(const std::string& path, const Value& value) {
    return writeTextFile(path, json_parser::stringify(value, 2) + "\n");
}

bool readJsonFile(const std::string& path, Value& value, std::string& error) {
    std::string contents;
    if (!readTextFile(path, contents)) {
        error = "Nao foi possivel ler " + path + ".";
        return false;
    }
    try {
        value = json_parser::parse(contents);
    } catch (const std::exception& exception) {
        error = std::string("JSON invalido em ") + path + ": " + exception.what();
        return false;
    }
    return true;
}

bool isValidModel(const std::string& model) {
    if (model.empty() || model.size() > 80) {
        return false;
    }
    for (unsigned char character : model) {
        if (!std::isalnum(character) && character != '-' &&
            character != '_' && character != '.') {
            return false;
        }
    }
    return true;
}

bool loadConfig(AppConfig& config, std::string& error, bool& created) {
    created = false;
    if (!makeDirectories(kAppDirectory) || !makeDirectories(kPatchDirectory)) {
        error = "Nao foi possivel criar as pastas do aplicativo no SD.";
        return false;
    }

    struct stat status {};
    if (stat(kConfigPath.c_str(), &status) != 0) {
        Value::Object defaults;
        defaults["api_key"] = kDefaultApiKey;
        defaults["title_id"] = kDefaultTitleId;
        defaults["model"] = kDefaultModel;
        defaults["detected_game_name"] = "";
        defaults["sound_enabled"] = true;
        if (!writeJsonFile(kConfigPath, Value(std::move(defaults)))) {
            error = "Nao foi possivel criar config.json no SD.";
            return false;
        }
        created = true;
        return true;
    }

    Value contents;
    if (!readJsonFile(kConfigPath, contents, error) || !contents.isObject()) {
        if (error.empty()) {
            error = "config.json deve conter um objeto JSON.";
        }
        return false;
    }

    config.apiKey = getString(contents, "api_key", kDefaultApiKey);
    config.titleId = getString(contents, "title_id", kDefaultTitleId);
    config.model = getString(contents, "model", kDefaultModel);
    config.detectedGameName = getString(contents, "detected_game_name");
    const Value* soundEnabled = getMember(contents, "sound_enabled");
    config.soundEnabled = soundEnabled == nullptr || !soundEnabled->isBoolean()
        ? true : soundEnabled->asBoolean();
    bool changed = false;
    if (getMember(contents, "api_key") == nullptr ||
        !getMember(contents, "api_key")->isString()) {
        contents["api_key"] = kDefaultApiKey;
        config.apiKey = kDefaultApiKey;
        changed = true;
    }
    if (getMember(contents, "title_id") == nullptr ||
        !getMember(contents, "title_id")->isString()) {
        contents["title_id"] = kDefaultTitleId;
        config.titleId = kDefaultTitleId;
        changed = true;
    }
    if (config.titleId.empty()) {
        config.titleId = kDefaultTitleId;
        contents["title_id"] = kDefaultTitleId;
        changed = true;
    }
    if (getMember(contents, "model") == nullptr ||
        !getMember(contents, "model")->isString()) {
        contents["model"] = kDefaultModel;
        config.model = kDefaultModel;
        changed = true;
    }
    if (getMember(contents, "detected_game_name") == nullptr ||
        !getMember(contents, "detected_game_name")->isString()) {
        contents["detected_game_name"] = config.detectedGameName;
        changed = true;
    }
    if (soundEnabled == nullptr || !soundEnabled->isBoolean()) {
        contents["sound_enabled"] = true;
        changed = true;
    }
    if (changed && !writeJsonFile(kConfigPath, contents)) {
        error = "Nao foi possivel atualizar config.json no SD.";
        return false;
    }
    if (!patch_exporter::validTitleId(config.titleId)) {
        error = "title_id deve conter exatamente 16 caracteres hexadecimais.";
        return false;
    }
    if (!isValidModel(config.model)) {
        error = "model contem caracteres invalidos para a URL da API.";
        return false;
    }
    return true;
}

bool saveConfig(const AppConfig& config, std::string& error) {
    Value::Object contents;
    contents["api_key"] = config.apiKey;
    contents["title_id"] = config.titleId;
    contents["model"] = config.model;
    contents["detected_game_name"] = config.detectedGameName;
    contents["sound_enabled"] = config.soundEnabled;
    if (!writeJsonFile(kConfigPath, Value(std::move(contents)))) {
        error = "Nao foi possivel salvar config.json.";
        return false;
    }
    return true;
}

std::string trim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

bool isValidApiKey(const std::string& key) {
    if (key.size() < 20 || key.size() > 256 ||
        key.compare(0, 4, "AIza") != 0) {
        return false;
    }
    return std::all_of(key.begin(), key.end(), [](unsigned char character) {
        return std::isalnum(character) || character == '_' || character == '-';
    });
}

std::string normalizeApiKey(const std::string& input) {
    std::string key;
    key.reserve(input.size());
    for (unsigned char character : input) {
        if (!std::isspace(character)) {
            key.push_back(static_cast<char>(character));
        }
    }
    return key;
}

bool importApiKey(AppConfig& config, std::string& message) {
    const std::string candidates[] = {
        "sdmc:/key.txt",
        kAppDirectory + "/key.txt"
    };
    for (const std::string& path : candidates) {
        std::string contents;
        if (!readTextFile(path, contents)) {
            continue;
        }
        const std::string imported = normalizeApiKey(contents);
        if (!isValidApiKey(imported)) {
            continue;
        }
        const AppConfig previous = config;
        config.apiKey = imported;
        std::string saveError;
        if (!saveConfig(config, saveError)) {
            config = previous;
            message = saveError;
            return false;
        }
        if (std::remove(path.c_str()) != 0 && errno != ENOENT) {
            message = "API Key salva, mas nao foi possivel remover " + path + ".";
            return false;
        }
        message = "API Key importada automaticamente!";
        return true;
    }
    return false;
}

bool scanInstalledGames(std::vector<InstalledGame>& games) {
    games.clear();
    constexpr s32 kPageSize = 64;
    s32 offset = 0;
    while (true) {
        NsApplicationRecord records[kPageSize]{};
        s32 entries = 0;
        const Result result = nsListApplicationRecord(
            records, kPageSize, offset, &entries);
        if (R_FAILED(result)) {
            return false;
        }
        if (entries <= 0) {
            break;
        }
        for (s32 index = 0; index < entries; ++index) {
            std::unique_ptr<NsApplicationControlData> control(
                new (std::nothrow) NsApplicationControlData{});
            if (!control) {
                return false;
            }
            u64 actualSize = 0;
            if (R_FAILED(nsGetApplicationControlData(
                    NsApplicationControlSource_Storage,
                    records[index].application_id, control.get(),
                    sizeof(NsApplicationControlData), &actualSize)) ||
                actualSize < sizeof(NacpStruct)) {
                continue;
            }
            NacpLanguageEntry* language = nullptr;
            if (R_FAILED(nacpGetLanguageEntry(&control->nacp, &language)) ||
                language == nullptr) {
                continue;
            }
            const std::size_t nameLength =
                strnlen(language->name, sizeof(language->name));
            if (nameLength == 0) {
                continue;
            }
            char titleId[17] = {};
            std::snprintf(titleId, sizeof(titleId), "%016" PRIX64,
                          static_cast<uint64_t>(records[index].application_id));
            games.push_back({std::string(language->name, nameLength), titleId});
        }
        offset += entries;
        if (entries < kPageSize) {
            break;
        }
    }
    return true;
}

int fcGamePriority(const std::string& name) {
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::toupper(character));
                   });
    const bool eaSportsFc = upper.find("EA SPORTS FC") != std::string::npos;
    const bool fcTwentySeven =
        upper.find("FC 27") != std::string::npos ||
        name.find("FC™ 27") != std::string::npos ||
        (eaSportsFc && upper.find("27") != std::string::npos);
    const bool fcTwentySix =
        upper.find("FC 26") != std::string::npos ||
        name.find("FC™ 26") != std::string::npos ||
        (eaSportsFc && upper.find("26") != std::string::npos);
    const bool fcTwentyFive =
        upper.find("FC 25") != std::string::npos ||
        name.find("FC™ 25") != std::string::npos ||
        (eaSportsFc && upper.find("25") != std::string::npos);
    const bool fcTwentyFour =
        upper.find("FC 24") != std::string::npos ||
        name.find("FC™ 24") != std::string::npos ||
        (eaSportsFc && upper.find("24") != std::string::npos);
    if (fcTwentySeven) return 4;
    if (fcTwentySix) return 3;
    if (fcTwentyFive) return 2;
    if (fcTwentyFour) return 1;
    return 0;
}

std::size_t findBestFcGame(const std::vector<InstalledGame>& games) {
    std::size_t best = games.size();
    int bestPriority = 0;
    for (std::size_t index = 0; index < games.size(); ++index) {
        const int priority = fcGamePriority(games[index].name);
        if (priority > bestPriority) {
            best = index;
            bestPriority = priority;
        }
    }
    return best;
}

bool showKeyboard(const char* header, std::size_t maxLength, std::string& output) {
    SwkbdConfig keyboard;
    char buffer[2001] = {};
    if (R_FAILED(swkbdCreate(&keyboard, 0))) {
        return false;
    }
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetHeaderText(&keyboard, header);
    swkbdConfigSetStringLenMax(&keyboard, static_cast<u32>(maxLength));
    const Result result = swkbdShow(&keyboard, buffer, sizeof(buffer));
    swkbdClose(&keyboard);
    if (R_FAILED(result)) {
        return false;
    }
    output = trim(buffer);
    return !output.empty();
}

std::string currentTimestamp() {
    const std::time_t now = std::time(nullptr);
    const std::tm* utc = std::gmtime(&now);
    if (utc == nullptr) {
        return "unknown";
    }
    char buffer[32] = {};
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", utc) == 0) {
        return "unknown";
    }
    return buffer;
}

std::string filenameTimestamp() {
    const std::time_t now = std::time(nullptr);
    return std::to_string(static_cast<long long>(now));
}

std::string makeSlug(const std::string& name) {
    std::string slug;
    bool previousDash = false;
    for (unsigned char character : name) {
        if (std::isalnum(character)) {
            slug.push_back(static_cast<char>(std::tolower(character)));
            previousDash = false;
        } else if (!slug.empty() && !previousDash) {
            slug.push_back('-');
            previousDash = true;
        }
        if (slug.size() >= 48) {
            break;
        }
    }
    while (!slug.empty() && slug.back() == '-') {
        slug.pop_back();
    }
    return slug.empty() ? "fc27-patch" : slug;
}

std::vector<std::string> listSavedPatches() {
    std::vector<std::string> patches;
    DIR* directory = opendir(kPatchDirectory.c_str());
    if (directory == nullptr) {
        return patches;
    }
    while (dirent* entry = readdir(directory)) {
        const std::string name(entry->d_name);
        if (name.size() > 5 && name.compare(name.size() - 5, 5, ".json") == 0) {
            patches.push_back(name);
        }
    }
    closedir(directory);
    std::sort(patches.begin(), patches.end(), [](const std::string& left,
                                                  const std::string& right) {
        struct stat leftStatus {};
        struct stat rightStatus {};
        const std::string leftPath = kPatchDirectory + "/" + left;
        const std::string rightPath = kPatchDirectory + "/" + right;
        const bool leftExists = stat(leftPath.c_str(), &leftStatus) == 0;
        const bool rightExists = stat(rightPath.c_str(), &rightStatus) == 0;
        if (leftExists && rightExists && leftStatus.st_mtime != rightStatus.st_mtime) {
            return leftStatus.st_mtime > rightStatus.st_mtime;
        }
        return left < right;
    });
    return patches;
}

std::string maskApiKey(const std::string& apiKey) {
    if (apiKey == kDefaultApiKey || apiKey.empty()) {
        return "nao configurada";
    }
    if (apiKey.size() <= 4) {
        return "****";
    }
    return "****" + apiKey.substr(apiKey.size() - 4);
}

std::string activePatchName(const std::string& titleId) {
    if (!patch_exporter::validTitleId(titleId)) {
        return "Title ID invalido";
    }
    const std::string manifestPath =
        patch_exporter::getRomfsDirectory(titleId) + "/ai_patch_manifest.json";
    Value manifest;
    std::string error;
    if (!readJsonFile(manifestPath, manifest, error) || !manifest.isObject()) {
        return "Nenhum";
    }
    return getString(manifest, "patch_name", "Desconhecido");
}

std::string wifiStatus(bool nifmReady) {
    if (!nifmReady) {
        return "indisponivel";
    }
    NifmInternetConnectionType connectionType{};
    NifmInternetConnectionStatus connectionStatus{};
    u32 wifiStrength = 0;
    if (R_FAILED(nifmGetInternetConnectionStatus(
            &connectionType, &wifiStrength, &connectionStatus))) {
        return "indisponivel";
    }
    if (connectionStatus != NifmInternetConnectionStatus_Connected) {
        return "offline";
    }
    return connectionType == NifmInternetConnectionType_WiFi ? "Wi-Fi online" : "online";
}

std::size_t countField(const Value& patch, const char* field) {
    const Value* value = patch.find(field);
    return value != nullptr && value->isArray() ? value->asArray().size() : 0;
}

bool extractGeminiText(const Value& response, std::string& text,
                       std::string& error) {
    const Value* candidates = response.find("candidates");
    if (candidates == nullptr || !candidates->isArray() ||
        candidates->asArray().empty()) {
        error = "A API nao retornou candidatos. Verifique a chave e a quota.";
        return false;
    }
    const Value& candidate = candidates->asArray()[0];
    const Value* content = candidate.find("content");
    const Value* parts = content == nullptr ? nullptr : content->find("parts");
    if (parts == nullptr || !parts->isArray() || parts->asArray().empty()) {
        error = "A resposta Gemini nao contem content.parts.";
        return false;
    }
    const Value* textValue = parts->asArray()[0].find("text");
    if (textValue == nullptr || !textValue->isString()) {
        error = "A resposta Gemini nao contem texto JSON.";
        return false;
    }
    text = textValue->asString();
    return true;
}

std::string stripMarkdownFence(const std::string& source) {
    std::string text = trim(source);
    if (text.compare(0, 3, "```") == 0) {
        const std::size_t lineEnd = text.find('\n');
        if (lineEnd != std::string::npos) {
            text = text.substr(lineEnd + 1);
        }
        const std::size_t closingFence = text.rfind("```");
        if (closingFence != std::string::npos) {
            text.erase(closingFence);
        }
    }
    return trim(text);
}

std::size_t receiveHttpBody(char* data, std::size_t size, std::size_t count,
                            void* context) {
    HttpResponse* response = static_cast<HttpResponse*>(context);
    if (size != 0 && count > static_cast<std::size_t>(-1) / size) {
        response->tooLarge = true;
        return 0;
    }
    const std::size_t bytes = size * count;
    if (bytes > kMaxResponseBytes - response->body.size()) {
        response->tooLarge = true;
        return 0;
    }
    try {
        response->body.append(data, bytes);
    } catch (...) {
        response->allocationFailed = true;
        return 0;
    }
    return bytes;
}

std::size_t discardHttpBody(char*, std::size_t size, std::size_t count,
                            void*) {
    return size * count;
}

Value makeGeminiRequest(const std::string& prompt) {
    const std::string instructions =
        "You create structured proposals for an EA Sports FC 27 mod. Return only a "
        "valid JSON object, without Markdown, with exactly these top-level fields: "
        "patch_name (string), summary (string), transfers (array of objects), "
        "players (array of objects), teams (array of objects), and locale_edits "
        "(array of objects). Every player object must have id (integer or string), "
        "name (string), overall (integer 1-99), potential (integer 1-99), position "
        "(string), age (integer 10-60), nationality (string), and team_id (integer "
        "or string). Every locale_edits item must have key and value strings. Use "
        "realistic descriptive field names for transfers and teams. Do not invent "
        "binary game asset formats or claim that a proposal has been tested in-game.";
    Value::Object systemPart;
    systemPart["text"] = instructions;
    Value::Array systemParts;
    systemParts.emplace_back(std::move(systemPart));
    Value::Object systemInstruction;
    systemInstruction["parts"] = Value(std::move(systemParts));

    Value::Object userPart;
    userPart["text"] = prompt;
    Value::Array userParts;
    userParts.emplace_back(std::move(userPart));
    Value::Object userContent;
    userContent["parts"] = Value(std::move(userParts));
    Value::Array contents;
    contents.emplace_back(std::move(userContent));

    Value::Object generationConfig;
    generationConfig["responseMimeType"] = "application/json";
    Value::Object request;
    request["systemInstruction"] = Value(std::move(systemInstruction));
    request["contents"] = Value(std::move(contents));
    request["generationConfig"] = Value(std::move(generationConfig));
    return Value(std::move(request));
}

bool requestPatch(const AppConfig& config, const std::string& prompt,
                  Value& patch, std::string& error) {
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        error = "Nao foi possivel iniciar libcurl.";
        return false;
    }
    char* escapedKey = curl_easy_escape(
        curl, config.apiKey.c_str(), static_cast<int>(config.apiKey.size()));
    if (escapedKey == nullptr) {
        curl_easy_cleanup(curl);
        error = "Nao foi possivel codificar a chave Gemini.";
        return false;
    }
    const std::string url = std::string(kGeminiBaseUrl) + config.model +
                            ":generateContent?key=" + escapedKey;
    curl_free(escapedKey);

    const std::string requestBody =
        json_parser::stringify(makeGeminiRequest(prompt));
    HttpResponse response;
    curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
    if (headers == nullptr) {
        curl_easy_cleanup(curl);
        error = "Nao foi possivel alocar os cabecalhos HTTP.";
        return false;
    }

    bool optionsOk = true;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_URL, url.c_str()) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_POST, 1L) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_POSTFIELDS, requestBody.c_str()) == CURLE_OK;
    optionsOk &= curl_easy_setopt(
                     curl, CURLOPT_POSTFIELDSIZE,
                     static_cast<long>(requestBody.size())) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receiveHttpBody) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_CAINFO, kCaBundlePath.c_str()) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L) == CURLE_OK;
    optionsOk &= curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) == CURLE_OK;

    CURLcode result = CURLE_OK;
    long httpStatus = 0;
    if (optionsOk) {
        result = curl_easy_perform(curl);
        if (result == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpStatus);
        }
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (!optionsOk) {
        error = "Falha ao configurar a requisicao HTTPS.";
        return false;
    }
    if (result != CURLE_OK) {
        error = std::string("Falha HTTPS: ") + curl_easy_strerror(result) +
                ". A verificacao de certificados esta habilitada.";
        if (response.tooLarge) {
            error = "A resposta HTTPS excedeu o limite de 2 MiB.";
        }
        if (response.allocationFailed) {
            error = "Memoria insuficiente para receber a resposta HTTPS.";
        }
        return false;
    }
    if (httpStatus < 200 || httpStatus >= 300) {
        error = "A API Gemini retornou HTTP " + std::to_string(httpStatus) + ".";
        return false;
    }

    Value apiResponse;
    try {
        apiResponse = json_parser::parse(response.body);
    } catch (const std::exception& exception) {
        error = std::string("Resposta HTTP nao e JSON valido: ") + exception.what();
        return false;
    }
    std::string responseText;
    if (!extractGeminiText(apiResponse, responseText, error)) {
        return false;
    }
    try {
        patch = json_parser::parse(stripMarkdownFence(responseText));
    } catch (const std::exception& exception) {
        error = std::string("O texto do Gemini nao e JSON valido: ") + exception.what();
        return false;
    }
    return patch_exporter::validatePatch(patch, error);
}

std::string makePatchPath(const Value& patch) {
    const std::string slug = makeSlug(getString(patch, "patch_name", "fc27-patch"));
    std::string path = kPatchDirectory + "/" + slug + "-" +
                       filenameTimestamp() + ".json";
    unsigned int suffix = 1;
    struct stat status {};
    while (stat(path.c_str(), &status) == 0) {
        path = kPatchDirectory + "/" + slug + "-" + filenameTimestamp() +
               "-" + std::to_string(suffix++) + ".json";
    }
    return path;
}

bool saveGeneratedPatch(Value& patch, const std::string& prompt,
                        const AppConfig& config, std::string& error,
                        std::string& savedPath) {
    patch["original_prompt"] = prompt;
    patch["created_at"] = currentTimestamp();
    if (!patch_exporter::validatePatch(patch, error)) {
        return false;
    }
    if (!makeDirectories(kPatchDirectory)) {
        error = "Nao foi possivel criar a biblioteca de patches.";
        return false;
    }
    savedPath = makePatchPath(patch);
    patch["library_file"] = savedPath;
    if (!writeJsonFile(savedPath, patch) ||
        !writeJsonFile(kLastPatchPath, patch)) {
        error = "Nao foi possivel salvar o patch na biblioteca local.";
        return false;
    }
    if (!patch_exporter::exportPatchFiles(patch, config.titleId, error)) {
        return false;
    }
    return true;
}

bool generateFromPrompt(const AppConfig& config, const std::string& prompt,
                        bool caBundleReady, std::string& resultMessage) {
    if (config.apiKey == kDefaultApiKey || config.apiKey.empty()) {
        resultMessage = "Configure api_key em " + kConfigPath + " antes de usar Gemini.";
        return false;
    }
    if (!patch_exporter::validTitleId(config.titleId)) {
        resultMessage = "Title ID invalido. Configure-o com [L].";
        return false;
    }
    if (!isValidModel(config.model)) {
        resultMessage = "Model invalido em config.json; use um nome de modelo simples.";
        return false;
    }
    if (!caBundleReady) {
        resultMessage = "Bundle de certificados indisponivel: " + kCaBundlePath;
        return false;
    }

    Value patch;
    std::string error;
    if (!requestPatch(config, prompt, patch, error)) {
        resultMessage = error;
        return false;
    }
    std::string savedPath;
    if (!saveGeneratedPatch(patch, prompt, config, error, savedPath)) {
        resultMessage = error + "\nArquivo da biblioteca: " + savedPath;
        return false;
    }
    resultMessage = "Patch aplicado: " + getString(patch, "patch_name") +
                    "\nSalvo em: " + savedPath +
                    "\nLayeredFS: " +
                    patch_exporter::getRomfsDirectory(config.titleId);
    return true;
}

const std::vector<std::string>& presets() {
    static const std::vector<std::string> values = {
        "Atualizar transferências recentes e elencos do Brasileirão Série A",
        "Licenciar nomes reais de clubes, ligas e competições brasileiras",
        "Atualizar overalls e potenciais das principais promessas sub-21",
        "Criar elenco clássico All-Stars com lendas do futebol mundial"
    };
    return values;
}

struct PatchEntry {
    std::string filename;
    std::string title;
    std::string summary;
    std::string prompt;
    bool active = false;
};

std::vector<PatchEntry> loadPatchEntries(const std::string& titleId) {
    std::vector<PatchEntry> entries;
    const std::string activeName = activePatchName(titleId);
    for (const std::string& filename : listSavedPatches()) {
        PatchEntry entry;
        entry.filename = filename;
        Value patch;
        std::string error;
        if (readJsonFile(kPatchDirectory + "/" + filename, patch, error) &&
            patch.isObject()) {
            entry.title = getString(patch, "patch_name", filename);
            entry.summary = getString(patch, "summary", "Sem resumo.");
            entry.prompt = getString(patch, "original_prompt");
            entry.active = entry.title == activeName;
        } else {
            entry.title = filename;
            entry.summary = "JSON invalido; pressione Minus para remover.";
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

bool activateSavedPatch(const std::string& filename, const AppConfig& config,
                        std::string& message) {
    Value patch;
    std::string error;
    if (!readJsonFile(kPatchDirectory + "/" + filename, patch, error) ||
        !patch_exporter::validatePatch(patch, error)) {
        message = error;
        return false;
    }
    if (!patch_exporter::exportPatchFiles(patch, config.titleId, error)) {
        message = error;
        return false;
    }
    if (!writeJsonFile(kLastPatchPath, patch)) {
        message = "Patch aplicado, mas nao foi possivel atualizar o relatorio local.";
        return false;
    }
    message = "Patch ativado: " + getString(patch, "patch_name") +
              "\nLayeredFS: " + patch_exporter::getRomfsDirectory(config.titleId);
    return true;
}

std::string reportForPatch(const std::string& path, const AppConfig& config) {
    Value patch;
    std::string error;
    if (!readJsonFile(path, patch, error) || !patch.isObject()) {
        return error.empty() ? "Relatorio de patch invalido." : error;
    }
    return "Patch: " + getString(patch, "patch_name", "sem nome") +
           "\nResumo: " + getString(patch, "summary", "sem resumo") +
           "\nJogadores: " + std::to_string(countField(patch, "players")) +
           "\nTransferencias: " + std::to_string(countField(patch, "transfers")) +
           "\nTimes: " + std::to_string(countField(patch, "teams")) +
           "\nTextos alterados: " + std::to_string(countField(patch, "locale_edits")) +
           "\nArquivo: " + getString(patch, "library_file", path) +
           "\nLua: " + patch_exporter::getRomfsDirectory(config.titleId) +
           "/data/fifarna/lua/assets/ai_squad_overrides.lua" +
           "\nStrings: " + patch_exporter::getRomfsDirectory(config.titleId) +
           "/data/locale/ai_patch_strings.txt" +
           "\nINI: " + patch_exporter::getRomfsDirectory(config.titleId) +
           "/locale.ini" +
           "\nManifesto: " + patch_exporter::getRomfsDirectory(config.titleId) +
           "/ai_patch_manifest.json";
}

bool testGeminiConnection(const AppConfig& config, std::string& message) {
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        message = "Nao foi possivel iniciar libcurl.";
        return false;
    }
    char* escapedKey = curl_easy_escape(
        curl, config.apiKey.c_str(), static_cast<int>(config.apiKey.size()));
    if (escapedKey == nullptr) {
        curl_easy_cleanup(curl);
        message = "Nao foi possivel codificar a chave da API.";
        return false;
    }
    const std::string url = std::string(kGeminiBaseUrl) + config.model +
                            "?key=" + escapedKey;
    curl_free(escapedKey);
    CURLcode result = curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    }
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    }
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    }
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_CAINFO, kCaBundlePath.c_str());
    }
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    }
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    }
    if (result == CURLE_OK) {
        result = curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discardHttpBody);
    }
    long status = 0;
    if (result == CURLE_OK) {
        result = curl_easy_perform(curl);
        if (result == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        }
    }
    curl_easy_cleanup(curl);
    if (result != CURLE_OK) {
        message = std::string("Conexao Gemini falhou: ") + curl_easy_strerror(result);
        return false;
    }
    if (status < 200 || status >= 300) {
        message = "Gemini respondeu HTTP " + std::to_string(status) +
                  ". Confira a chave e a quota.";
        return false;
    }
    message = "Conexao HTTPS e chave Gemini validadas com sucesso.";
    return true;
}

bool configureTitleId(AppConfig& config, std::string& message) {
    std::string titleId;
    if (!showKeyboard("Digite o Title ID (16 digitos hex)", 16, titleId)) {
        return false;
    }
    if (!patch_exporter::validTitleId(titleId)) {
        message = "Title ID invalido. Sao necessarios 16 caracteres hexadecimais.";
        return false;
    }
    const std::string previous = config.titleId;
    const std::string previousGame = config.detectedGameName;
    config.titleId = titleId;
    config.detectedGameName.clear();
    if (!saveConfig(config, message)) {
        config.titleId = previous;
        config.detectedGameName = previousGame;
        return false;
    }
    message = "Title ID salvo: " + config.titleId;
    return true;
}

bool configureApiKey(AppConfig& config, std::string& message) {
    std::string apiKey;
    if (!showKeyboard("Digite ou cole a chave da API Gemini", 256, apiKey)) {
        return false;
    }
    apiKey = normalizeApiKey(apiKey);
    if (!isValidApiKey(apiKey)) {
        message = "Chave invalida. A chave deve iniciar com AIza e ter ate 256 caracteres.";
        return false;
    }
    const std::string previous = config.apiKey;
    config.apiKey = apiKey;
    if (!saveConfig(config, message)) {
        config.apiKey = previous;
        return false;
    }
    message = "API Key salva.";
    return true;
}

std::string batteryStatus(bool psmReady) {
    if (!psmReady) {
        return "--";
    }
    u32 percentage = 0;
    if (R_FAILED(psmGetBatteryChargePercentage(&percentage))) {
        return "--";
    }
    return std::to_string(percentage) + "%";
}

void buildUiState(graphical_ui::State& state,
                  const AppConfig& config,
                  const std::vector<PatchEntry>& patches,
                  const std::vector<InstalledGame>& games,
                  const std::string& activeName,
                  const std::string& networkStatus,
                  const std::string& battery,
                  bool sidebarFocus,
                  const std::string& notice,
                  bool createdConfig,
                  const std::string& configError) {
    state.wifiStatus = networkStatus;
    state.wifiOnline = networkStatus == "Wi-Fi online" || networkStatus == "online";
    state.apiConfigured = isValidApiKey(config.apiKey);
    state.titleId = config.titleId;
    state.detectedGameName = config.detectedGameName;
    state.battery = battery;
    state.activePatch = activeName;
    state.sidebarFocus = sidebarFocus;
    state.notice = notice;
    if (createdConfig || !state.apiConfigured) {
        state.notice = "Edite " + kConfigPath + " para configurar sua API Key.";
    } else if (!configError.empty() && state.notice.empty()) {
        state.notice = configError;
    }
    state.cards.clear();

    switch (state.page) {
        case graphical_ui::Page::Generate:
            state.pageTitle = "Gerar Patch com IA";
            state.pageDescription = "Descreva a alteracao; Gemini prepara o patch e exporta para LayeredFS.";
            state.cards.push_back({"Criar patch personalizado",
                                   "Abra o teclado do Switch e descreva seu pedido para o FC 27.",
                                   state.apiConfigured ? "GEMINI AI" : "CONFIGURAR"});
            for (auto iterator = patches.rbegin();
                 iterator != patches.rend() && state.cards.size() < 5; ++iterator) {
                if (!iterator->prompt.empty()) {
                    state.cards.push_back({"Repetir: " + iterator->title,
                                           iterator->prompt, "RECENTE"});
                }
            }
            state.footer = sidebarFocus
                ? "[A] Abrir aba   [Direita] Conteudo   [Cima/Baixo] Abas   [+] Sair"
                : "[A] Novo patch   [Cima/Baixo] Navegar   [Esquerda] Abas   [B] Relatorio   [+] Sair";
            state.countLabel = std::to_string(state.cards.size()) + " ITENS";
            break;
        case graphical_ui::Page::Presets:
            state.pageTitle = "Presets Rapidos";
            state.pageDescription = "Escolha uma ideia pronta e gere seu patch em um passo.";
            for (const std::string& preset : presets()) {
                state.cards.push_back({preset, "Gerar uma proposta estruturada para o EA Sports FC 27.",
                                       "PRONTO"});
            }
            state.footer = sidebarFocus
                ? "[A] Abrir aba   [Direita] Conteudo   [Cima/Baixo] Abas   [+] Sair"
                : "[A] Gerar preset   [Cima/Baixo] Navegar   [Esquerda] Abas   [B] Relatorio   [+] Sair";
            state.countLabel = "4 PRESETS";
            break;
        case graphical_ui::Page::Library:
            state.pageTitle = "Biblioteca de Patches";
            state.pageDescription = "Ative, revise ou remova os patches salvos neste console.";
            for (const PatchEntry& patch : patches) {
                state.cards.push_back({patch.title, patch.summary,
                                       patch.active ? "ATIVO NO JOGO" : "PRONTO"});
            }
            if (state.cards.empty()) {
                state.cards.push_back({"Biblioteca vazia",
                                       "Gere seu primeiro patch na aba Gerar Patch (IA).",
                                       "SEM PATCHES"});
            }
            state.cards.push_back({
                "Limpar Tudo / Restaurar Jogo Original",
                "Remove todos os patches do EA FC 27 caso o jogo trave ou fique bugado.",
                "ANTI-BUG", true});
            state.footer = sidebarFocus
                ? "[A] Abrir aba   [Direita] Conteudo   [Cima/Baixo] Abas   [+] Sair"
                : "[A] Ativar   [X] Desativar   [Y] Detalhes   [-] Excluir   [B] Relatorio   [+] Sair";
            state.countLabel = std::to_string(patches.size()) + " PATCHES";
            break;
        case graphical_ui::Page::Settings:
            state.pageTitle = "Configuracoes";
            state.pageDescription = "Identidade do jogo, API do Gemini e certificados HTTPS.";
            state.cards.push_back({
                "Configurar API Key via QR Code (Celular)",
                "Servidor HTTPS local de uso unico; confira a impressao digital no Switch.",
                "RECOMENDADO"});
            state.cards.push_back({"Jogo / Title ID",
                                   (config.detectedGameName.empty()
                                        ? "Jogo nao detectado"
                                        : config.detectedGameName) +
                                       " | " + config.titleId,
                                   patch_exporter::validTitleId(config.titleId)
                                       ? "CONFIGURADO" : "CONFIGURAR"});
            state.cards.push_back({"Chave da API Gemini",
                                   maskApiKey(config.apiKey) + "  |  Teclado / key.txt",
                                   state.apiConfigured ? "CONFIGURADA" : "PENDENTE"});
            state.cards.push_back({"Sons da Interface",
                                   config.soundEnabled ? "Efeitos sonoros ativados"
                                                       : "Efeitos sonoros desativados",
                                   config.soundEnabled ? "ATIVADO" : "DESATIVADO"});
            state.cards.push_back({"Testar conexao Gemini",
                                   "Verifica HTTPS, certificado raiz e acesso ao modelo " +
                                       config.model + ".",
                                   "TESTAR"});
            state.cards.push_back({"Certificados TLS",
                                   kCaBundlePath + "  |  GTS Root R1 + R4",
                                   "CA BUNDLE"});
            state.cards.push_back({
                "Limpar Tudo / Restaurar Jogo Original",
                "Remove todos os patches do EA FC 27 caso o jogo trave ou fique bugado.",
                "ANTI-BUG", true});
            state.footer = sidebarFocus
                ? "[A] Abrir aba   [Direita] Conteudo   [Cima/Baixo] Abas   [+] Sair"
                : "[A] Abrir/editar   [Cima/Baixo] Navegar   [Esquerda] Abas   [B] Relatorio   [+] Sair";
            state.countLabel = "7 OPCOES";
            break;
        case graphical_ui::Page::GamePicker:
            state.pageTitle = "Selecionar jogo instalado";
            state.pageDescription = "Escolha um aplicativo instalado ou informe o Title ID manualmente.";
            state.cards.push_back({"Digitar Title ID manualmente",
                                   "Use o teclado do Switch para informar 16 digitos hexadecimais.",
                                   "MANUAL"});
            for (const InstalledGame& game : games) {
                state.cards.push_back({game.name, game.titleId,
                                       game.titleId == config.titleId
                                           ? "SELECIONADO" : "SELECIONAR"});
            }
            if (games.empty()) {
                state.cards[0].description =
                    "O servico de jogos nao esta disponivel; a configuracao manual continua ativa.";
            }
            state.footer = "[A] Selecionar   [B] Voltar   [Cima/Baixo] Navegar   [+] Sair";
            state.countLabel = std::to_string(games.size()) + " JOGOS";
            break;
    }
    state.selectedCard = state.cards.empty()
        ? 0 : std::min(state.selectedCard, state.cards.size() - 1);
    if (sidebarFocus) {
        state.footer += "   [Direita] Selecionar";
    }
    state.footer += "   [ZR] Limpar Tudo (Anti-Bug)";
}

}  // namespace

int main() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    const bool nsReady = R_SUCCEEDED(nsInitialize());
    std::vector<InstalledGame> installedGames;
    if (nsReady) {
        scanInstalledGames(installedGames);
    }

    const bool nifmReady = R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
    const bool psmReady = R_SUCCEEDED(psmInitialize());
    const Result socketResult = socketInitializeDefault();
    const bool socketReady = R_SUCCEEDED(socketResult);
    const bool curlReady = socketReady &&
        curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;

    AppConfig config;
    bool createdConfig = false;
    std::string configError;
    const bool configReady = loadConfig(config, configError, createdConfig);
    if (!configReady && configError.empty()) {
        configError = "Configuracao indisponivel.";
    }
    std::vector<std::string> startupToasts;
    const std::size_t bestFcGame = findBestFcGame(installedGames);
    if (bestFcGame < installedGames.size()) {
        const InstalledGame& detected = installedGames[bestFcGame];
        const bool hasDefaultTitle =
            config.titleId.empty() || config.titleId == kDefaultTitleId;
        if (hasDefaultTitle) {
            const AppConfig previous = config;
            config.titleId = detected.titleId;
            config.detectedGameName = detected.name;
            std::string saveError;
            if (configReady && saveConfig(config, saveError)) {
                startupToasts.push_back(
                    "Jogo detectado: " + detected.name +
                    " (" + detected.titleId + ")");
            } else if (!saveError.empty()) {
                config = previous;
                configError = saveError;
            } else {
                config = previous;
            }
        } else {
            const std::string previousGameName = config.detectedGameName;
            for (const InstalledGame& game : installedGames) {
                if (game.titleId == config.titleId) {
                    config.detectedGameName = game.name;
                    break;
                }
            }
            if (config.detectedGameName != previousGameName) {
                std::string saveError;
                if (!saveConfig(config, saveError)) {
                    config.detectedGameName = previousGameName;
                    configError = saveError;
                }
            }
            startupToasts.push_back(
                "Jogo detectado: " + detected.name +
                " (" + detected.titleId + ")");
        }
    }
    std::string importedKeyMessage;
    const bool importedApiKey = configReady &&
        importApiKey(config, importedKeyMessage);
    if (importedApiKey) {
        startupToasts.push_back(importedKeyMessage);
    } else if (!importedKeyMessage.empty()) {
        configError = importedKeyMessage;
    }
    const std::string startupToast =
        startupToasts.empty() ? "" : startupToasts.front();
    std::string caError;
    const bool caBundleReady = ensureCaBundle(caError);
    if (!caBundleReady) {
        if (!configError.empty()) {
            configError += "\n";
        }
        configError += caError;
    }

    graphical_ui::Interface interface;
    std::string uiError;
    if (!interface.initialize(uiError)) {
        if (curlReady) {
            curl_global_cleanup();
        }
        if (socketReady) {
            socketExit();
        }
        if (psmReady) {
            psmExit();
        }
        if (nifmReady) {
            nifmExit();
        }
        if (nsReady) {
            nsExit();
        }
        return 1;
    }

    ui_sound::Effects sounds;
    if (config.soundEnabled && !sounds.initialize()) {
        if (!configError.empty()) {
            configError += "\n";
        }
        configError += "Audio SDL2 indisponivel; efeitos sonoros desativados nesta sessao.";
    } else if (!startupToast.empty()) {
        sounds.playSuccess();
    }

    PadState pad;
    padInitializeDefault(&pad);
    graphical_ui::State uiState;
    graphical_ui::Page page = graphical_ui::Page::Generate;
    bool sidebarFocus = true;
    std::size_t selectedCard = 0;
    std::size_t selectedPage = 0;
    std::vector<PatchEntry> patches = loadPatchEntries(config.titleId);
    std::string activeName = activePatchName(config.titleId);
    std::string notice;
    std::string toastMessage = startupToast;
    bool toastSuccess = false;
    Uint32 toastUntil = toastMessage.empty() ? 0 : SDL_GetTicks() + 3000;
    std::size_t nextStartupToast = startupToasts.empty() ? 0 : 1;
    std::string modalTitle;
    std::string modalBody;
    std::size_t modalScroll = 0;
    bool deleteConfirmation = false;
    bool cleanupConfirmation = false;
    bool loading = false;
    bool pendingExit = false;
    bool workerIsTest = false;
    std::atomic<bool> workerDone{true};
    std::thread worker;
    web_config::Server phoneServer;
    std::string workerMessage;
    bool workerSuccess = false;
    bool running = true;
    std::string networkStatus = wifiStatus(nifmReady);
    std::string battery = batteryStatus(psmReady);
    Uint32 nextStatusRefresh = SDL_GetTicks() + 1000;
    Uint32 nextAnalogRepeat = 0;
    Uint32 frameRemainder = 0;

    const graphical_ui::Page pages[] = {
        graphical_ui::Page::Generate,
        graphical_ui::Page::Presets,
        graphical_ui::Page::Library,
        graphical_ui::Page::Settings
    };

    const auto setModal = [&](const std::string& title, const std::string& body) {
        modalTitle = title;
        modalBody = body;
        modalScroll = 0;
        deleteConfirmation = false;
    };

    const auto showToast = [&](const std::string& message,
                               bool success = false) {
        toastMessage = message;
        toastSuccess = success;
        toastUntil = SDL_GetTicks() + 3000;
        nextStartupToast = startupToasts.size();
    };

    const auto changePage = [&](std::size_t index) {
        if (index >= 4) {
            return;
        }
        if (selectedPage != index) {
            sounds.playTabSwitch();
        }
        selectedPage = index;
        page = pages[index];
        selectedCard = 0;
        if (page == graphical_ui::Page::Settings) {
            std::string importMessage;
            if (importApiKey(config, importMessage)) {
                showToast(importMessage);
                sounds.playSuccess();
            } else if (!importMessage.empty()) {
                setModal("Importacao da API Key", importMessage);
                sounds.playError();
            }
        }
    };

    const auto launchPatch = [&](const std::string& prompt) {
        if (!curlReady) {
            setModal("Rede indisponivel", "A inicializacao de socket/libcurl falhou.");
            return;
        }
        if (worker.joinable()) {
            worker.join();
        }
        const AppConfig configSnapshot = config;
        workerMessage.clear();
        workerSuccess = false;
        workerIsTest = false;
        workerDone.store(false, std::memory_order_relaxed);
        loading = true;
        modalTitle.clear();
        try {
            worker = std::thread([&, prompt, configSnapshot]() {
                workerSuccess = generateFromPrompt(
                    configSnapshot, prompt, caBundleReady, workerMessage);
                workerDone.store(true, std::memory_order_release);
            });
        } catch (const std::exception& exception) {
            workerDone.store(true, std::memory_order_release);
            loading = false;
            setModal("Falha ao iniciar", exception.what());
        }
    };

    const auto launchConnectionTest = [&]() {
        if (!curlReady || !caBundleReady || !uiState.apiConfigured) {
            setModal("Configuracao pendente",
                     !uiState.apiConfigured
                         ? "Configure api_key em " + kConfigPath + "."
                         : "Rede ou cacert.pem indisponivel.");
            return;
        }
        if (worker.joinable()) {
            worker.join();
        }
        const AppConfig configSnapshot = config;
        workerMessage.clear();
        workerSuccess = false;
        workerIsTest = true;
        workerDone.store(false, std::memory_order_relaxed);
        loading = true;
        modalTitle.clear();
        try {
            worker = std::thread([&, configSnapshot]() {
                workerSuccess = testGeminiConnection(configSnapshot, workerMessage);
                workerDone.store(true, std::memory_order_release);
            });
        } catch (const std::exception& exception) {
            workerDone.store(true, std::memory_order_release);
            loading = false;
            setModal("Falha ao iniciar", exception.what());
        }
    };

    const auto refreshLibrary = [&]() {
        patches = loadPatchEntries(config.titleId);
        activeName = activePatchName(config.titleId);
    };

    const auto requestEmergencyCleanup = [&]() {
        modalTitle = "Limpar tudo e restaurar o jogo?";
        modalBody =
            "[A] Remover Mods do Jogo (Recomendado)\n"
            "Remove apenas os arquivos do mod; preserva biblioteca e API Key.\n\n"
            "[X] Limpeza Total (Jogo + Patches Salvos)\n"
            "Remove mods e JSONs salvos; preserva config.json e cacert.pem.\n\n"
            "[B] Cancelar sem apagar nada";
        modalScroll = 0;
        deleteConfirmation = false;
        cleanupConfirmation = true;
    };

    const auto confirmEmergencyCleanup = [&](bool clearSavedPatches) {
        std::string cleanupError;
        const bool cleaned = patch_exporter::cleanAllInjectedMods(
            config.titleId, clearSavedPatches, cleanupError);
        refreshLibrary();
        if (page == graphical_ui::Page::Library) {
            selectedCard = patches.empty()
                ? 1 : std::min(selectedCard, patches.size());
        }
        modalTitle.clear();
        modalBody.clear();
        cleanupConfirmation = false;
        if (cleaned) {
            activeName = "Nenhum";
            showToast("Limpeza concluida! Jogo restaurado ao original.", true);
            sounds.playSuccess();
        } else {
            activeName = activePatchName(config.titleId);
            setModal("Limpeza incompleta", cleanupError);
            sounds.playError();
        }
    };

    const auto startPhoneSetup = [&]() {
        if (!nifmReady || !socketReady) {
            setModal("Rede indisponivel",
                     "Inicialize a rede Wi-Fi do Switch antes de configurar pelo celular.");
            sounds.playError();
            return;
        }
        u32 localAddress = 0;
        if (R_FAILED(nifmGetCurrentIpAddress(&localAddress)) ||
            localAddress == 0) {
            setModal("IP local indisponivel",
                     "Conecte o Switch ao Wi-Fi e tente novamente.");
            sounds.playError();
            return;
        }
        std::string startError;
        const bool started = phoneServer.start(
            localAddress,
            [&](const std::string& key, std::string& saveError) {
                if (!isValidApiKey(key)) {
                    saveError = "A chave precisa iniciar com AIza e ter ate 256 caracteres.";
                    return false;
                }
                const std::string previous = config.apiKey;
                config.apiKey = key;
                if (!saveConfig(config, saveError)) {
                    config.apiKey = previous;
                    return false;
                }
                return true;
            },
            startError);
        if (!started) {
            setModal("Servidor HTTPS indisponivel", startError);
            sounds.playError();
            return;
        }
        modalTitle.clear();
        modalBody.clear();
        cleanupConfirmation = false;
        sounds.playConfirm();
    };

    const auto openReport = [&](const std::string& path, const std::string& title) {
        setModal(title, reportForPatch(path, config));
    };

    const auto deleteSelectedPatch = [&]() {
        if (page != graphical_ui::Page::Library || patches.empty() ||
            patches.size() <= selectedCard) {
            setModal("Biblioteca vazia", "Nao ha patch selecionado para excluir.");
            return;
        }
        const std::string path =
            kPatchDirectory + "/" + patches[selectedCard].filename;
        if (std::remove(path.c_str()) != 0) {
            setModal("Falha ao excluir", "Nao foi possivel remover o arquivo selecionado.");
            return;
        }
        refreshLibrary();
        selectedCard = patches.empty() ? 0 :
            std::min(selectedCard, patches.size() - 1);
        setModal("Patch removido",
                 "O JSON foi removido da biblioteca. Arquivos ja aplicados no "
                 "LayeredFS permanecem ate serem desativados.");
    };

    const auto activateSelectedPatch = [&]() {
        if (patches.empty() || selectedCard >= patches.size()) {
            setModal("Biblioteca vazia", "Gere ou importe um patch antes de ativar.");
            return;
        }
        std::string result;
        const bool activated = activateSavedPatch(
            patches[selectedCard].filename, config, result);
        refreshLibrary();
        setModal(activated ? "Patch ativado" : "Falha ao ativar", result);
        if (activated) {
            showToast("Patch aplicado no LayeredFS.");
            sounds.playSuccess();
        } else {
            sounds.playError();
        }
    };

    const auto deactivateCurrentPatch = [&]() {
        std::string error;
        const bool deactivated =
            patch_exporter::deactivatePatchFiles(config.titleId, error);
        refreshLibrary();
        setModal(deactivated ? "LayeredFS atualizado" : "Falha ao desativar",
                 error.empty() ? "Os arquivos gerados foram removidos."
                               : error);
        if (deactivated) {
            sounds.playSuccess();
            showToast("Mod do aplicativo desativado.");
        } else {
            sounds.playError();
        }
    };

    const auto selectInstalledGame = [&](const InstalledGame& game) {
        const AppConfig previous = config;
        config.titleId = game.titleId;
        config.detectedGameName = game.name;
        std::string saveError;
        if (!saveConfig(config, saveError)) {
            config = previous;
            setModal("Falha ao salvar jogo", saveError);
            sounds.playError();
            return;
        }
        refreshLibrary();
        page = graphical_ui::Page::Settings;
        selectedPage = 3;
        selectedCard = 0;
        showToast("Jogo selecionado: " + game.name + " (" + game.titleId + ")");
        sounds.playSuccess();
    };

    const auto performAction = [&]() {
        sounds.playConfirm();
        if (sidebarFocus) {
            sidebarFocus = false;
            if (page == graphical_ui::Page::Settings) {
                std::string importMessage;
                if (importApiKey(config, importMessage)) {
                    showToast(importMessage);
                    sounds.playSuccess();
                } else if (!importMessage.empty()) {
                    setModal("Importacao da API Key", importMessage);
                    sounds.playError();
                }
            }
            return;
        }
        if (page == graphical_ui::Page::Generate) {
            if (selectedCard == 0) {
                std::string prompt;
                if (showKeyboard("Descreva o patch (ate 500 caracteres)", 500, prompt)) {
                    launchPatch(prompt);
                }
            } else {
                const std::size_t patchIndex =
                    patches.size() > selectedCard - 1
                        ? patches.size() - selectedCard : patches.size();
                if (patchIndex < patches.size() &&
                    !patches[patchIndex].prompt.empty()) {
                    launchPatch(patches[patchIndex].prompt);
                }
            }
        } else if (page == graphical_ui::Page::Presets) {
            if (selectedCard < presets().size()) {
                launchPatch(presets()[selectedCard]);
            }
        } else if (page == graphical_ui::Page::Library) {
            const std::size_t cleanupIndex =
                patches.empty() ? 1 : patches.size();
            if (selectedCard == cleanupIndex) {
                requestEmergencyCleanup();
            } else if (selectedCard < patches.size()) {
                activateSelectedPatch();
            }
        } else if (page == graphical_ui::Page::GamePicker) {
            if (selectedCard == 0) {
                std::string message;
                if (configureTitleId(config, message)) {
                    refreshLibrary();
                    showToast(message);
                    sounds.playSuccess();
                    page = graphical_ui::Page::Settings;
                    selectedPage = 3;
                    selectedCard = 0;
                } else if (!message.empty()) {
                    setModal("Title ID", message);
                    sounds.playError();
                }
            } else if (selectedCard - 1 < installedGames.size()) {
                selectInstalledGame(installedGames[selectedCard - 1]);
            }
        } else if (page == graphical_ui::Page::Settings) {
            if (selectedCard == 0) {
                startPhoneSetup();
            } else if (selectedCard == 1) {
                page = graphical_ui::Page::GamePicker;
                selectedCard = 0;
            } else if (selectedCard == 2) {
                std::string message;
                if (configureApiKey(config, message)) {
                    showToast(message);
                    sounds.playSuccess();
                } else if (!message.empty()) {
                    setModal("Chave da API Gemini", message);
                    sounds.playError();
                }
            } else if (selectedCard == 3) {
                const bool previous = config.soundEnabled;
                config.soundEnabled = !config.soundEnabled;
                std::string saveError;
                if (!saveConfig(config, saveError)) {
                    config.soundEnabled = previous;
                    setModal("Falha ao salvar sons", saveError);
                    sounds.playError();
                } else if (config.soundEnabled) {
                    if (!sounds.initialize()) {
                        config.soundEnabled = false;
                        std::string rollbackError;
                        saveConfig(config, rollbackError);
                        setModal("Audio indisponivel",
                                 rollbackError.empty()
                                     ? "Nao foi possivel abrir o dispositivo SDL2."
                                     : "Nao foi possivel abrir o dispositivo SDL2 nem "
                                       "restaurar a configuracao: " + rollbackError);
                        sounds.playError();
                    } else {
                        showToast("Sons da interface ativados.");
                        sounds.playSuccess();
                    }
                } else {
                    sounds.playConfirm();
                    showToast("Sons da interface desativados.");
                    sounds.shutdown();
                }
            } else if (selectedCard == 4) {
                launchConnectionTest();
            } else if (selectedCard == 5) {
                setModal("Certificados TLS",
                         caBundleReady
                             ? "cacert.pem disponivel em:\n" + kCaBundlePath +
                                   "\nRaizes incluídas: GTS Root R1 e GTS Root R4.\n"
                                   "A verificacao de certificado HTTPS permanece ativa."
                             : "Bundle de CA indisponivel:\n" + caError);
            } else if (selectedCard == 6) {
                requestEmergencyCleanup();
            }
        }
    };

    while (running && appletMainLoop()) {
        const Uint32 frameStart = SDL_GetTicks();
        if (loading && workerDone.load(std::memory_order_acquire)) {
            if (worker.joinable()) {
                worker.join();
            }
            loading = false;
            setModal(workerIsTest
                         ? (workerSuccess ? "Conexao confirmada" : "Falha na conexao")
                         : (workerSuccess ? "Patch aplicado" : "Falha ao gerar patch"),
                     workerMessage);
            if (workerSuccess) {
                sounds.playSuccess();
                showToast(workerIsTest ? "Conexao Gemini validada."
                                       : "Patch aplicado no LayeredFS.");
            } else {
                sounds.playError();
            }
            if (!workerIsTest) {
                refreshLibrary();
            }
            if (pendingExit) {
                running = false;
            }
        }

        if (phoneServer.active()) {
            const web_config::Server::Event event = phoneServer.poll();
            if (event == web_config::Server::Event::KeySaved) {
                phoneServer.stop();
                showToast("API Key recebida pelo celular!");
                sounds.playSuccess();
            } else if (event == web_config::Server::Event::Error) {
                sounds.playError();
                if (!phoneServer.active()) {
                    setModal("Servidor HTTPS encerrado",
                             phoneServer.status());
                }
            }
        }

        if (SDL_TICKS_PASSED(SDL_GetTicks(), nextStatusRefresh)) {
            networkStatus = wifiStatus(nifmReady);
            battery = batteryStatus(psmReady);
            activeName = activePatchName(config.titleId);
            nextStatusRefresh = SDL_GetTicks() + 1000;
        }

        uiState.page = page;
        if (toastUntil != 0 && SDL_TICKS_PASSED(SDL_GetTicks(), toastUntil)) {
            if (nextStartupToast < startupToasts.size()) {
                toastMessage = startupToasts[nextStartupToast++];
                toastUntil = SDL_GetTicks() + 3000;
            } else {
                toastMessage.clear();
                toastSuccess = false;
                toastUntil = 0;
            }
        }
        buildUiState(uiState, config, patches, installedGames, activeName,
                     networkStatus, battery,
                     sidebarFocus, notice, createdConfig, configError);
        uiState.toastMessage = toastMessage;
        uiState.toastSuccess = toastSuccess;
        uiState.webSetupActive = phoneServer.active();
        uiState.webSetupUrl = phoneServer.url();
        uiState.webSetupFingerprint = phoneServer.fingerprint();
        uiState.webSetupStatus = phoneServer.status();
        uiState.loading = loading;
        uiState.modalTitle = modalTitle;
        uiState.modalBody = modalBody;
        uiState.modalScroll = modalScroll;
        uiState.selectedCard = selectedCard;
        interface.render(uiState);

        bool touchAction = false;
        int touchedX = -1;
        int touchedY = -1;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                pendingExit = true;
                if (!loading) {
                    running = false;
                }
            } else if (event.type == SDL_FINGERDOWN) {
                touchedX = static_cast<int>(event.tfinger.x * 1280.0f);
                touchedY = static_cast<int>(event.tfinger.y * 720.0f);
            }
        }

        if (loading) {
            padUpdate(&pad);
            if ((padGetButtonsDown(&pad) & HidNpadButton_Plus) != 0) {
                pendingExit = true;
            }
        } else {
            padUpdate(&pad);
            const u64 buttons = padGetButtonsDown(&pad);
            int navigation = 0;
            if ((buttons & HidNpadButton_Up) != 0) {
                navigation = -1;
            } else if ((buttons & HidNpadButton_Down) != 0) {
                navigation = 1;
            }
            const HidAnalogStickState stick = padGetStickPos(&pad, 0);
            const Uint32 now = SDL_GetTicks();
            if (navigation == 0 && (stick.y > 15000 || stick.y < -15000) &&
                SDL_TICKS_PASSED(now, nextAnalogRepeat)) {
                navigation = stick.y > 15000 ? -1 : 1;
                nextAnalogRepeat = now + 220;
            } else if (stick.y <= 15000 && stick.y >= -15000) {
                nextAnalogRepeat = now;
            }

            if (phoneServer.active()) {
                if ((buttons & HidNpadButton_B) != 0) {
                    phoneServer.stop();
                    sounds.playBack();
                } else if ((buttons & HidNpadButton_Plus) != 0) {
                    phoneServer.stop();
                    running = false;
                }
            } else if (!modalTitle.empty()) {
                if (cleanupConfirmation &&
                    (buttons & HidNpadButton_A) != 0) {
                    confirmEmergencyCleanup(false);
                } else if (cleanupConfirmation &&
                           (buttons & HidNpadButton_X) != 0) {
                    confirmEmergencyCleanup(true);
                } else if (cleanupConfirmation &&
                           (buttons & HidNpadButton_B) != 0) {
                    modalTitle.clear();
                    modalBody.clear();
                    cleanupConfirmation = false;
                    sounds.playBack();
                } else if (!cleanupConfirmation && deleteConfirmation &&
                           (buttons & HidNpadButton_A) != 0) {
                    sounds.playConfirm();
                    deleteSelectedPatch();
                } else if ((buttons & HidNpadButton_B) != 0) {
                    sounds.playBack();
                    modalTitle.clear();
                    modalBody.clear();
                    deleteConfirmation = false;
                } else if (navigation != 0) {
                    const std::size_t lineCount =
                        static_cast<std::size_t>(std::count(
                            modalBody.begin(), modalBody.end(), '\n')) + 1;
                    if (navigation > 0) {
                        modalScroll = std::min(modalScroll + 1,
                            lineCount > 11 ? lineCount - 11 : 0);
                    } else if (modalScroll > 0) {
                        --modalScroll;
                    }
                }
            } else {
                if (touchedX >= 16 && touchedX < 310 &&
                    touchedY >= 88 && touchedY < 88 + 4 * 92) {
                    const std::size_t tappedPage =
                        static_cast<std::size_t>((touchedY - 88) / 92);
                    changePage(tappedPage);
                    sidebarFocus = false;
                } else if (touchedX >= 310 && touchedY >= 180 &&
                           touchedY < 180 + 4 * 102) {
                    const std::size_t firstCard =
                        selectedCard >= 4 ? selectedCard - 3 : 0;
                    const std::size_t row =
                        static_cast<std::size_t>((touchedY - 180) / 102);
                    const std::size_t tappedCard = firstCard + row;
                    if (tappedCard < uiState.cards.size()) {
                        selectedCard = tappedCard;
                        sidebarFocus = false;
                        touchAction = true;
                    }
                }

                if (navigation != 0) {
                    sounds.playMove();
                    if (sidebarFocus) {
                        const int pageCount = 4;
                        const int current = static_cast<int>(selectedPage);
                        const std::size_t nextPage = static_cast<std::size_t>(
                            (current + navigation + pageCount) % pageCount);
                        changePage(nextPage);
                    } else if (!uiState.cards.empty()) {
                        const std::size_t count = uiState.cards.size();
                        selectedCard = navigation > 0
                            ? (selectedCard + 1) % count
                            : (selectedCard + count - 1) % count;
                    }
                }

                if ((buttons & HidNpadButton_Left) != 0) {
                    sidebarFocus = true;
                } else if ((buttons & HidNpadButton_Right) != 0) {
                    sidebarFocus = false;
                }
                if ((buttons & HidNpadButton_L) != 0 ||
                    (buttons & HidNpadButton_R) != 0) {
                    const int direction =
                        (buttons & HidNpadButton_R) != 0 ? 1 : -1;
                    const int current = static_cast<int>(selectedPage);
                    const std::size_t nextPage = static_cast<std::size_t>(
                        (current + direction + 4) % 4);
                    changePage(nextPage);
                }

                if ((buttons & HidNpadButton_ZR) != 0 &&
                    !cleanupConfirmation) {
                    sounds.playConfirm();
                    requestEmergencyCleanup();
                } else if ((buttons & HidNpadButton_Plus) != 0) {
                    running = false;
                } else if ((buttons & HidNpadButton_B) != 0) {
                    sounds.playBack();
                    if (page == graphical_ui::Page::GamePicker) {
                        page = graphical_ui::Page::Settings;
                        selectedPage = 3;
                        selectedCard = 0;
                    } else {
                        openReport(kLastPatchPath, "Relatorio do ultimo patch");
                    }
                } else if ((buttons & HidNpadButton_Minus) != 0 &&
                           page == graphical_ui::Page::Library) {
                    if (!patches.empty() && selectedCard < patches.size()) {
                        modalTitle = "Excluir patch?";
                        modalBody = "Excluir " + patches[selectedCard].title +
                                    " da biblioteca?\n[A] Confirmar   [B] Cancelar";
                        modalScroll = 0;
                        deleteConfirmation = true;
                    }
                } else if ((buttons & HidNpadButton_X) != 0 &&
                           page == graphical_ui::Page::Library) {
                    sounds.playConfirm();
                    deactivateCurrentPatch();
                } else if ((buttons & HidNpadButton_Y) != 0 &&
                           page == graphical_ui::Page::Library) {
                    sounds.playConfirm();
                    if (!patches.empty() && selectedCard < patches.size()) {
                        openReport(kPatchDirectory + "/" +
                                       patches[selectedCard].filename,
                                   "Detalhes do patch");
                    }
                } else if ((buttons & HidNpadButton_A) != 0 || touchAction) {
                    performAction();
                }
            }
        }

        frameRemainder += 1000;
        const Uint32 frameDuration = frameRemainder / 60;
        frameRemainder %= 60;
        const Uint32 elapsed = SDL_GetTicks() - frameStart;
        if (elapsed < frameDuration) {
            SDL_Delay(frameDuration - elapsed);
        }
    }

    if (worker.joinable()) {
        worker.join();
    }
    sounds.shutdown();
    interface.shutdown();

    if (curlReady) {
        curl_global_cleanup();
    }
    if (socketReady) {
        socketExit();
    }
    if (nifmReady) {
        nifmExit();
    }
    if (psmReady) {
        psmExit();
    }
    if (nsReady) {
        nsExit();
    }
    return 0;
}
