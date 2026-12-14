#include <switch.h>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace {

using json = nlohmann::json;

constexpr const char* kConfigDirectory = "sdmc:/switch/FC27-Gemini-Patcher";
constexpr const char* kConfigPath = "sdmc:/switch/FC27-Gemini-Patcher/config.json";
constexpr const char* kLastPatchPath = "sdmc:/switch/FC27-Gemini-Patcher/last_patch.json";
constexpr const char* kDefaultApiKey = "COLE_SUA_API_KEY_AQUI";
constexpr const char* kDefaultTitleId = "0100000000000000";

struct AppConfig {
    std::string apiKey;
    std::string titleId;
};

struct HttpResponse {
    std::string body;
};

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

            if (current != "sdmc:") {
                if (mkdir(current.c_str(), 0777) != 0 && errno != EEXIST) {
                    return false;
                }
            }
        }

        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    return true;
}

bool writeJsonFile(const std::string& path, const json& value) {
    std::ofstream output(path);
    if (!output) {
        return false;
    }
    output << value.dump(2) << '\n';
    return output.good();
}

bool loadConfig(AppConfig& config, std::string& error) {
    if (!makeDirectories(kConfigDirectory)) {
        error = "Nao foi possivel criar a pasta de configuracao no SD.";
        return false;
    }

    json contents = json::object();
    bool shouldWrite = false;
    std::ifstream input(kConfigPath);
    if (input) {
        try {
            input >> contents;
        } catch (const json::exception& exception) {
            error = std::string("config.json invalido: ") + exception.what();
            return false;
        }
        if (!contents.is_object()) {
            error = "config.json deve conter um objeto JSON.";
            return false;
        }
    } else {
        shouldWrite = true;
    }

    if (!contents.contains("api_key") || !contents["api_key"].is_string()) {
        contents["api_key"] = kDefaultApiKey;
        shouldWrite = true;
    }
    if (!contents.contains("title_id") || !contents["title_id"].is_string()) {
        contents["title_id"] = kDefaultTitleId;
        shouldWrite = true;
    }

    config.apiKey = contents["api_key"].get<std::string>();
    config.titleId = contents["title_id"].get<std::string>();

    if (shouldWrite && !writeJsonFile(kConfigPath, contents)) {
        error = "Nao foi possivel gravar config.json no SD.";
        return false;
    }
    return true;
}

bool validTitleId(const std::string& titleId) {
    return titleId.size() == 16 &&
           std::all_of(titleId.begin(), titleId.end(), [](unsigned char character) {
               return std::isxdigit(character) != 0;
           });
}

std::size_t receiveBody(char* data, std::size_t size, std::size_t count, void* context) {
    const std::size_t bytes = size * count;
    auto* response = static_cast<HttpResponse*>(context);
    response->body.append(data, bytes);
    return bytes;
}

std::string trim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string removeMarkdownFence(const std::string& text) {
    std::string cleaned = trim(text);
    if (cleaned.compare(0, 3, "```") == 0) {
        const std::size_t firstLineEnd = cleaned.find('\n');
        if (firstLineEnd != std::string::npos) {
            cleaned = cleaned.substr(firstLineEnd + 1);
        }
        const std::size_t closingFence = cleaned.rfind("```");
        if (closingFence != std::string::npos) {
            cleaned.erase(closingFence);
        }
    }
    return trim(cleaned);
}

bool validatePatch(const json& patch, std::string& error) {
    if (!patch.is_object()) {
        error = "A resposta precisa ser um objeto JSON.";
        return false;
    }

    for (const char* field : {"players", "transfers", "locale_edits"}) {
        const auto iterator = patch.find(field);
        if (iterator == patch.end() || !iterator->is_array()) {
            error = std::string("A resposta precisa conter o array '") + field + "'.";
            return false;
        }
        if (!std::all_of(iterator->begin(), iterator->end(), [](const json& item) {
                return item.is_object();
            })) {
            error = std::string("Todos os itens de '") + field + "' devem ser objetos JSON.";
            return false;
        }
    }
    return true;
}

bool requestPatch(const std::string& apiKey, const std::string& prompt, json& patch,
                  std::string& error) {
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        error = "Nao foi possivel inicializar o cliente HTTPS.";
        return false;
    }

    char* escapedKey = curl_easy_escape(curl, apiKey.c_str(), static_cast<int>(apiKey.size()));
    if (escapedKey == nullptr) {
        curl_easy_cleanup(curl);
        error = "Nao foi possivel codificar a chave da API.";
        return false;
    }

    const std::string url =
        std::string("https://generativelanguage.googleapis.com/v1beta/models/"
                    "gemini-2.5-flash:generateContent?key=") +
        escapedKey;
    curl_free(escapedKey);

    const std::string instructions =
        "Return ONLY a valid JSON object, without Markdown fences, with exactly these "
        "top-level arrays: players, transfers, locale_edits. Every array item must be "
        "a JSON object. Use descriptive fields and values for a proposed EA Sports FC 27 "
        "modification. Do not claim that unsupported game file formats are known. "
        "User request: ";
    const json part = {{"text", instructions + prompt}};
    const json content = {{"parts", json::array({part})}};
    const json request = {
        {"contents", json::array({content})},
        {"generationConfig", {{"responseMimeType", "application/json"}}}
    };
    const std::string requestBody = request.dump();
    HttpResponse response;
    curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
    if (headers == nullptr) {
        curl_easy_cleanup(curl);
        error = "Nao foi possivel preparar os cabecalhos HTTP.";
        return false;
    }
    CURLcode result = CURLE_OK;
    long httpStatus = 0;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, requestBody.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(requestBody.size()));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receiveBody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    result = curl_easy_perform(curl);
    if (result == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpStatus);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (result != CURLE_OK) {
        error = std::string("Falha HTTPS: ") + curl_easy_strerror(result) +
                ". A verificacao de certificados esta ativa.";
        return false;
    }
    if (httpStatus < 200 || httpStatus >= 300) {
        error = "A API Gemini retornou HTTP " + std::to_string(httpStatus) + ".";
        return false;
    }

    try {
        const json apiResponse = json::parse(response.body);
        const std::string responseText =
            apiResponse.at("candidates").at(0).at("content").at("parts").at(0).at("text")
                .get<std::string>();
        patch = json::parse(removeMarkdownFence(responseText));
    } catch (const json::exception& exception) {
        error = std::string("Resposta da API invalida: ") + exception.what();
        return false;
    }

    return validatePatch(patch, error);
}

bool savePatch(const json& patch, const std::string& titleId, std::string& error) {
    if (!writeJsonFile(kLastPatchPath, patch)) {
        error = "Nao foi possivel gravar last_patch.json na pasta do aplicativo.";
        return false;
    }

    const std::string romfsDirectory =
        std::string("sdmc:/atmosphere/contents/") + titleId + "/romfs";
    if (!makeDirectories(romfsDirectory)) {
        error = "Patch salvo, mas nao foi possivel criar a pasta LayeredFS.";
        return false;
    }
    const std::string romfsPatchPath = romfsDirectory + "/last_patch.json";
    if (!writeJsonFile(romfsPatchPath, patch)) {
        error = "Patch salvo, mas nao foi possivel gravar o JSON na pasta LayeredFS.";
        return false;
    }
    return true;
}

bool readLastPatch(json& patch, std::string& error) {
    std::ifstream input(kLastPatchPath);
    if (!input) {
        error = "Ainda nao existe um last_patch.json salvo.";
        return false;
    }
    try {
        input >> patch;
    } catch (const json::exception& exception) {
        error = std::string("last_patch.json invalido: ") + exception.what();
        return false;
    }
    return validatePatch(patch, error);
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

void displayPatchSummary() {
    consoleClear();
    json patch;
    std::string error;
    if (!readLastPatch(patch, error)) {
        std::printf("Erro: %s\n\nPressione qualquer botao para voltar.", error.c_str());
        consoleUpdate(NULL);
        waitForAnyButton();
        return;
    }

    std::printf("Ultimo patch salvo\n\n");
    for (const char* field : {"players", "transfers", "locale_edits"}) {
        const json& items = patch[field];
        std::printf("%s: %u\n", field, static_cast<unsigned int>(items.size()));
    }
    std::printf("\nResumo:\n");
    const std::string serialized = patch.dump(2);
    constexpr std::size_t kMaxSummaryLength = 1400;
    std::printf("%s%s\n\nPressione qualquer botao para voltar.",
                serialized.substr(0, kMaxSummaryLength).c_str(),
                serialized.size() > kMaxSummaryLength ? "\n..." : "");
    consoleUpdate(NULL);
    waitForAnyButton();
}

bool getPrompt(std::string& prompt) {
    SwkbdConfig keyboard;
    char buffer[1024] = {};
    if (R_FAILED(swkbdCreate(&keyboard, 0))) {
        return false;
    }
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetHeaderText(&keyboard, "Descreva a modificacao para o FC 27");
    const Result result = swkbdShow(&keyboard, buffer, sizeof(buffer));
    swkbdClose(&keyboard);
    if (R_FAILED(result)) {
        return false;
    }
    prompt = trim(buffer);
    return !prompt.empty();
}

}  // namespace

int main() {
    consoleInit(nullptr);
    bool socketInitialized = false;
    bool curlInitialized = false;

    const Result socketResult = socketInitializeDefault();
    if (R_SUCCEEDED(socketResult)) {
        socketInitialized = true;
    } else {
        std::printf("Falha ao inicializar a rede (0x%08X).\n",
                    static_cast<unsigned int>(socketResult));
    }

    if (socketInitialized && curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK) {
        curlInitialized = true;
    } else if (socketInitialized) {
        std::printf("Falha ao inicializar libcurl.\n");
    }

    AppConfig config;
    std::string error;
    bool configLoaded = false;
    if (curlInitialized) {
        configLoaded = loadConfig(config, error);
    }

    if (!configLoaded && curlInitialized) {
        std::printf("Erro: %s\n", error.c_str());
    }
    if (configLoaded && config.apiKey == kDefaultApiKey) {
        std::printf("Configure %s/config.json no SD.\n",
                    kConfigDirectory);
        std::printf("Preencha api_key com sua chave da API Gemini.\n");
    } else if (configLoaded && !validTitleId(config.titleId)) {
        std::printf("title_id invalido. Use exatamente 16 caracteres hexadecimais.\n");
        configLoaded = false;
    }

    if (!configLoaded || !curlInitialized) {
        std::printf("\nPressione + para sair.");
        consoleUpdate(nullptr);
        PadState waitPad;
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&waitPad);
        while (appletMainLoop()) {
            padUpdate(&waitPad);
            if ((padGetButtonsDown(&waitPad) & HidNpadButton_Plus) != 0) {
                break;
            }
            consoleUpdate(nullptr);
        }
    } else {
        PadState pad;
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&pad);

        while (appletMainLoop()) {
            padUpdate(&pad);
            const u64 buttons = padGetButtonsDown(&pad);

            if ((buttons & HidNpadButton_Plus) != 0) {
                break;
            }
            if ((buttons & HidNpadButton_A) != 0) {
                if (config.apiKey == kDefaultApiKey) {
                    consoleClear();
                    std::printf("Preencha api_key em:\n%s/config.json\n\n",
                                kConfigDirectory);
                    std::printf("Depois reinicie o aplicativo.");
                    consoleUpdate(nullptr);
                } else {
                    std::string prompt;
                    if (getPrompt(prompt)) {
                        consoleClear();
                        std::printf("Enviando pedido ao Gemini...\n");
                        consoleUpdate(nullptr);
                        json patch;
                        if (requestPatch(config.apiKey, prompt, patch, error) &&
                            savePatch(patch, config.titleId, error)) {
                            std::printf("Patch JSON salvo em:\n%s\n",
                                        kLastPatchPath);
                            std::printf("e na pasta LayeredFS do titulo %s.\n",
                                        config.titleId.c_str());
                        } else {
                            std::printf("Erro: %s\n", error.c_str());
                        }
                        std::printf("\nPressione qualquer botao para voltar.");
                        consoleUpdate(nullptr);
                        while (appletMainLoop()) {
                            padUpdate(&pad);
                            if (padGetButtonsDown(&pad) != 0) {
                                break;
                            }
                            consoleUpdate(nullptr);
                        }
                    }
                }
            }
            if ((buttons & HidNpadButton_B) != 0) {
                displayPatchSummary();
            }

            consoleClear();
            std::printf("FC27-Gemini-Patcher\n\n");
            std::printf("[A] Criar patch com Gemini\n");
            std::printf("[B] Exibir resumo do ultimo patch\n");
            std::printf("[+] Sair\n\n");
            std::printf("LayeredFS recebe o JSON gerado; ele nao e um\n");
            std::printf("formato de mod especifico do jogo.");
            consoleUpdate(nullptr);
        }
    }

    if (curlInitialized) {
        curl_global_cleanup();
    }
    if (socketInitialized) {
        socketExit();
    }
    consoleExit(nullptr);
    return 0;
}
