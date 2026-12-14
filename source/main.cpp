#include <switch.h>

#include "json_parser.hpp"
#include "patch_exporter.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>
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
    if (getMember(contents, "model") == nullptr ||
        !getMember(contents, "model")->isString()) {
        contents["model"] = kDefaultModel;
        config.model = kDefaultModel;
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
    std::sort(patches.begin(), patches.end());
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

void renderHome(const AppConfig& config, bool nifmReady, bool createdConfig,
                const std::string& configError) {
    consoleClear();
    std::printf("FC27-Gemini-Patcher | Gerenciador de Mods\n\n");
    std::printf("Rede: %s\n", wifiStatus(nifmReady).c_str());
    std::printf("API Key: %s\n", maskApiKey(config.apiKey).c_str());
    std::printf("Title ID: %s\n", config.titleId.c_str());
    std::printf("Patch ativo: %s\n", activePatchName(config.titleId).c_str());
    std::printf("Patches salvos: %u\n\n",
                static_cast<unsigned int>(listSavedPatches().size()));
    if (createdConfig || config.apiKey == kDefaultApiKey) {
        std::printf("Edite %s/config.json e configure api_key.\n\n",
                    kAppDirectory.c_str());
    } else if (!configError.empty()) {
        std::printf("Configuracao: %s\n\n", configError.c_str());
    }
    std::printf("[A] Gerar patch IA   [X] Presets rapidos\n");
    std::printf("[Y] Gerenciar patches salvos\n");
    std::printf("[L] Configurar Title ID   [B] Relatorio do ultimo patch\n");
    std::printf("[+] Sair\n");
    consoleUpdate(nullptr);
}

std::size_t countField(const Value& patch, const char* field) {
    const Value* value = patch.find(field);
    return value != nullptr && value->isArray() ? value->asArray().size() : 0;
}

void waitForAnyButton() {
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtons(&pad) == 0) {
            break;
        }
        consoleUpdate(nullptr);
    }
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) != 0) {
            break;
        }
        consoleUpdate(nullptr);
    }
}

void showMessage(const std::string& message) {
    consoleClear();
    std::printf("%s\n\nPressione qualquer botao para voltar.", message.c_str());
    consoleUpdate(nullptr);
    waitForAnyButton();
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

    consoleClear();
    std::printf("Consultando Gemini e preparando os arquivos do mod...\n");
    consoleUpdate(nullptr);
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

bool choosePreset(PadState& pad, std::string& prompt) {
    std::size_t selected = 0;
    while (appletMainLoop()) {
        consoleClear();
        std::printf("Presets rapidos - FC 27\nUse Cima/Baixo e A para escolher.\n\n");
        for (std::size_t index = 0; index < presets().size(); ++index) {
            std::printf("%c %s\n", index == selected ? '>' : ' ',
                        presets()[index].c_str());
        }
        std::printf("\n[B] Voltar");
        consoleUpdate(nullptr);

        padUpdate(&pad);
        const u64 buttons = padGetButtonsDown(&pad);
        if ((buttons & HidNpadButton_B) != 0) {
            return false;
        }
        if ((buttons & HidNpadButton_Up) != 0) {
            selected = (selected + presets().size() - 1) % presets().size();
        } else if ((buttons & HidNpadButton_Down) != 0) {
            selected = (selected + 1) % presets().size();
        } else if ((buttons & HidNpadButton_A) != 0) {
            prompt = presets()[selected];
            return true;
        }
    }
    return false;
}

bool confirmDelete(PadState& pad) {
    consoleClear();
    std::printf("Excluir este arquivo da biblioteca?\n[A] Confirmar   [B] Cancelar");
    consoleUpdate(nullptr);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtons(&pad) == 0) {
            break;
        }
    }
    while (appletMainLoop()) {
        padUpdate(&pad);
        const u64 buttons = padGetButtonsDown(&pad);
        if ((buttons & HidNpadButton_A) != 0) {
            return true;
        }
        if ((buttons & HidNpadButton_B) != 0) {
            return false;
        }
    }
    return false;
}

bool activateSavedPatch(const std::string& filename, const AppConfig& config,
                        std::string& message) {
    Value patch;
    std::string error;
    if (!readJsonFile(kPatchDirectory + "/" + filename, patch, error)) {
        message = error;
        return false;
    }
    if (!patch_exporter::validatePatch(patch, error)) {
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
              "\nLayeredFS: " +
              patch_exporter::getRomfsDirectory(config.titleId);
    return true;
}

void runPatchManager(PadState& pad, const AppConfig& config) {
    std::vector<std::string> files = listSavedPatches();
    if (files.empty()) {
        showMessage("A biblioteca de patches esta vazia.");
        return;
    }
    std::size_t selected = 0;
    while (appletMainLoop()) {
        consoleClear();
        std::printf("Gerenciador de patches (%u)\n", static_cast<unsigned int>(files.size()));
        std::printf("Ativo: %s\n\n", activePatchName(config.titleId).c_str());
        const std::size_t start = selected > 5 ? selected - 5 : 0;
        const std::size_t finish = std::min(files.size(), start + 11);
        for (std::size_t index = start; index < finish; ++index) {
            std::printf("%c %s\n", index == selected ? '>' : ' ',
                        files[index].c_str());
        }
        std::printf("\n[Cima/Baixo] Navegar  [A] Ativar  [R] Desativar\n");
        std::printf("[Minus] Excluir  [B] Voltar");
        consoleUpdate(nullptr);

        padUpdate(&pad);
        const u64 buttons = padGetButtonsDown(&pad);
        if ((buttons & HidNpadButton_B) != 0) {
            return;
        }
        if ((buttons & HidNpadButton_Up) != 0) {
            selected = (selected + files.size() - 1) % files.size();
        } else if ((buttons & HidNpadButton_Down) != 0) {
            selected = (selected + 1) % files.size();
        } else if ((buttons & HidNpadButton_A) != 0) {
            std::string message;
            activateSavedPatch(files[selected], config, message);
            showMessage(message);
        } else if ((buttons & HidNpadButton_R) != 0) {
            std::string error;
            if (patch_exporter::deactivatePatchFiles(config.titleId, error)) {
                showMessage(error.empty() ? "Arquivos gerados desativados do LayeredFS."
                                          : error);
            } else {
                showMessage(error);
            }
        } else if ((buttons & HidNpadButton_Minus) != 0 &&
                   confirmDelete(pad)) {
            const std::string path = kPatchDirectory + "/" + files[selected];
            if (std::remove(path.c_str()) != 0) {
                showMessage("Nao foi possivel excluir o arquivo selecionado.");
            } else {
                files = listSavedPatches();
                if (files.empty()) {
                    showMessage("Patch excluido. A biblioteca esta vazia.");
                    return;
                }
                selected = std::min(selected, files.size() - 1);
                showMessage("Patch excluido da biblioteca. Arquivos ja ativados permanecem; "
                            "use [R] para desativa-los.");
            }
        }
    }
}

void showLastPatchReport(const AppConfig& config) {
    Value patch;
    std::string error;
    if (!readJsonFile(kLastPatchPath, patch, error) || !patch.isObject()) {
        showMessage("Nenhum relatorio disponivel.\n" + error);
        return;
    }
    const std::string report =
        "Patch: " + getString(patch, "patch_name", "sem nome") +
        "\nResumo: " + getString(patch, "summary", "sem resumo") +
        "\nJogadores: " + std::to_string(countField(patch, "players")) +
        "\nTransferencias: " + std::to_string(countField(patch, "transfers")) +
        "\nTimes: " + std::to_string(countField(patch, "teams")) +
        "\nTextos: " + std::to_string(countField(patch, "locale_edits")) +
        "\nArquivo da biblioteca: " +
        getString(patch, "library_file", kLastPatchPath) +
        "\nLua: " + patch_exporter::getRomfsDirectory(config.titleId) +
        "/data/fifarna/lua/assets/ai_squad_overrides.lua" +
        "\nStrings: " + patch_exporter::getRomfsDirectory(config.titleId) +
        "/data/locale/ai_patch_strings.txt" +
        "\nINI: " + patch_exporter::getRomfsDirectory(config.titleId) +
        "/locale.ini" +
        "\nManifesto: " + patch_exporter::getRomfsDirectory(config.titleId) +
        "/ai_patch_manifest.json";
    showMessage(report);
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
    config.titleId = titleId;
    std::string error;
    if (!saveConfig(config, error)) {
        config.titleId = previous;
        message = error;
        return false;
    }
    message = "Title ID salvo: " + config.titleId;
    return true;
}

void waitForPlus() {
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if ((padGetButtonsDown(&pad) & HidNpadButton_Plus) != 0) {
            break;
        }
        consoleUpdate(nullptr);
    }
}

}  // namespace

int main() {
    consoleInit(nullptr);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    bool nifmReady = R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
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
    std::string caError;
    const bool caBundleReady = ensureCaBundle(caError);
    if (!caBundleReady) {
        if (!configError.empty()) {
            configError += "\n";
        }
        configError += caError;
    }

    if (!socketReady || !curlReady) {
        std::printf("Falha ao inicializar rede/libcurl.\n");
        std::printf("socket: 0x%08X\n", static_cast<unsigned int>(socketResult));
        std::printf("Pressione [+] para sair.");
        consoleUpdate(nullptr);
        waitForPlus();
    } else {
        PadState pad;
        padInitializeDefault(&pad);
        std::string message;
        while (appletMainLoop()) {
            renderHome(config, nifmReady, createdConfig, configError);
            padUpdate(&pad);
            const u64 buttons = padGetButtonsDown(&pad);

            if ((buttons & HidNpadButton_Plus) != 0) {
                break;
            }
            if ((buttons & HidNpadButton_A) != 0) {
                std::string prompt;
                if (showKeyboard("Descreva o patch (ate 500 caracteres)", 500, prompt)) {
                    generateFromPrompt(config, prompt, caBundleReady, message);
                    showMessage(message);
                }
            } else if ((buttons & HidNpadButton_X) != 0) {
                std::string prompt;
                if (choosePreset(pad, prompt)) {
                    generateFromPrompt(config, prompt, caBundleReady, message);
                    showMessage(message);
                }
            } else if ((buttons & HidNpadButton_Y) != 0) {
                runPatchManager(pad, config);
            } else if ((buttons & HidNpadButton_L) != 0) {
                message.clear();
                if (configureTitleId(config, message)) {
                    showMessage(message);
                } else if (!message.empty()) {
                    showMessage(message);
                }
            } else if ((buttons & HidNpadButton_B) != 0) {
                showLastPatchReport(config);
            }
        }
    }

    if (curlReady) {
        curl_global_cleanup();
    }
    if (socketReady) {
        socketExit();
    }
    if (nifmReady) {
        nifmExit();
    }
    consoleExit(nullptr);
    return 0;
}
