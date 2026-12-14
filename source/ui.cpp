#include "ui.hpp"
#include "qr_code.hpp"

#include <switch.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <sstream>

namespace graphical_ui {
namespace {

constexpr int kScreenWidth = 1280;
constexpr int kScreenHeight = 720;
constexpr int kHeaderHeight = 60;
constexpr int kSidebarWidth = 310;
constexpr int kFooterHeight = 48;
constexpr int kContentBottom = kScreenHeight - kFooterHeight;

const SDL_Color kBackground{15, 18, 24, 255};
const SDL_Color kHeader{22, 26, 34, 255};
const SDL_Color kSidebar{19, 23, 30, 255};
const SDL_Color kCard{30, 34, 42, 255};
const SDL_Color kCardSelected{42, 46, 54, 255};
const SDL_Color kFooter{14, 17, 22, 255};
const SDL_Color kWhite{245, 247, 250, 255};
const SDL_Color kMuted{151, 160, 174, 255};
const SDL_Color kOrange{255, 87, 34, 255};
const SDL_Color kBlue{67, 151, 255, 255};
const SDL_Color kGreen{61, 207, 123, 255};
const SDL_Color kRed{245, 85, 82, 255};
const SDL_Color kDanger{183, 28, 28, 255};
const SDL_Color kDangerBorder{255, 82, 82, 255};
const SDL_Color kPanel{24, 29, 37, 255};

std::map<std::string, SDL_Texture*> gTextCache;

const char* pageName(Page page) {
    switch (page) {
        case Page::Generate: return "Gerar Patch (IA)";
        case Page::Presets: return "Presets Rapidos";
        case Page::Library: return "Patches Salvos";
        case Page::Settings: return "Configuracoes";
        case Page::GamePicker: return "Selecionar jogo";
    }
    return "";
}

std::string cacheKey(const std::string& text, TTF_Font* font, SDL_Color color) {
    std::ostringstream key;
    key << reinterpret_cast<std::uintptr_t>(font) << ':' << static_cast<int>(color.r)
        << ':' << static_cast<int>(color.g) << ':' << static_cast<int>(color.b)
        << ':' << text;
    return key.str();
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream input(text);
    std::string line;
    while (std::getline(input, line)) {
        lines.push_back(line);
    }
    if (lines.empty()) {
        lines.emplace_back();
    }
    return lines;
}

}  // namespace

Interface::~Interface() {
    shutdown();
}

bool Interface::initialize(std::string& error) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        error = std::string("SDL_Init: ") + SDL_GetError();
        return false;
    }
    sdlReady_ = true;
    if (R_FAILED(plInitialize(PlServiceType_User))) {
        error = "plInitialize nao conseguiu abrir a fonte compartilhada do sistema.";
        shutdown();
        return false;
    }
    plReady_ = true;

    PlFontData fontData{};
    if (R_FAILED(plGetSharedFontByType(&fontData, PlSharedFontType_Standard)) ||
        fontData.address == nullptr || fontData.size == 0) {
        error = "plGetSharedFontByType(Standard) falhou.";
        shutdown();
        return false;
    }
    if (TTF_Init() != 0) {
        error = std::string("TTF_Init: ") + TTF_GetError();
        shutdown();
        return false;
    }
    ttfReady_ = true;

    const auto openSharedFont = [&fontData](int pointSize) -> TTF_Font* {
        SDL_RWops* source = SDL_RWFromConstMem(
            fontData.address, static_cast<int>(fontData.size));
        if (source == nullptr) {
            return nullptr;
        }
        return TTF_OpenFontRW(source, 1, pointSize);
    };
    titleFont_ = openSharedFont(26);
    bodyFont_ = openSharedFont(20);
    captionFont_ = openSharedFont(16);
    sidebarFont_ = openSharedFont(14);
    footerFont_ = openSharedFont(15);
    if (titleFont_ == nullptr || bodyFont_ == nullptr || captionFont_ == nullptr ||
        sidebarFont_ == nullptr || footerFont_ == nullptr) {
        error = std::string("Nao foi possivel abrir a fonte compartilhada: ") +
                TTF_GetError();
        shutdown();
        return false;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    window_ = SDL_CreateWindow("FC27 Gemini Patcher",
                               SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               kScreenWidth, kScreenHeight,
                               SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (window_ == nullptr) {
        error = std::string("SDL_CreateWindow: ") + SDL_GetError();
        shutdown();
        return false;
    }
    renderer_ = SDL_CreateRenderer(window_, -1,
                                   SDL_RENDERER_ACCELERATED |
                                       SDL_RENDERER_PRESENTVSYNC);
    if (renderer_ == nullptr) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED);
    }
    if (renderer_ == nullptr) {
        error = std::string("SDL_CreateRenderer: ") + SDL_GetError();
        shutdown();
        return false;
    }
    SDL_RenderSetLogicalSize(renderer_, kScreenWidth, kScreenHeight);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    return true;
}

void Interface::fillRect(int x, int y, int width, int height, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    const SDL_Rect rectangle{x, y, width, height};
    SDL_RenderFillRect(renderer_, &rectangle);
}

void Interface::drawText(const std::string& text, int x, int y, TTF_Font* font,
                         SDL_Color color) {
    if (text.empty() || font == nullptr || renderer_ == nullptr) {
        return;
    }
    const std::string key = cacheKey(text, font, color);
    SDL_Texture* texture = nullptr;
    const auto cached = gTextCache.find(key);
    if (cached != gTextCache.end()) {
        texture = cached->second;
    } else {
        if (gTextCache.size() >= 512) {
            for (auto& item : gTextCache) {
                SDL_DestroyTexture(item.second);
            }
            gTextCache.clear();
        }
        SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), color);
        if (surface == nullptr) {
            return;
        }
        texture = SDL_CreateTextureFromSurface(renderer_, surface);
        const int width = surface->w;
        const int height = surface->h;
        SDL_FreeSurface(surface);
        if (texture == nullptr) {
            return;
        }
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        gTextCache.emplace(key, texture);
        SDL_Rect destination{x, y, width, height};
        SDL_RenderCopy(renderer_, texture, nullptr, &destination);
        return;
    }
    int width = 0;
    int height = 0;
    SDL_QueryTexture(texture, nullptr, nullptr, &width, &height);
    const SDL_Rect destination{x, y, width, height};
    SDL_RenderCopy(renderer_, texture, nullptr, &destination);
}

void Interface::drawWrapped(const std::string& text, int x, int y, int maxWidth,
                            int maxLines, TTF_Font* font, SDL_Color color) {
    if (font == nullptr || maxLines <= 0) {
        return;
    }
    std::istringstream words(text);
    std::string word;
    std::string line;
    int lineNumber = 0;
    int lineHeight = TTF_FontLineSkip(font);
    while (words >> word) {
        const std::string candidate = line.empty() ? word : line + " " + word;
        int width = 0;
        TTF_SizeUTF8(font, candidate.c_str(), &width, nullptr);
        if (!line.empty() && width > maxWidth) {
            drawText(line, x, y + lineNumber * lineHeight, font, color);
            ++lineNumber;
            if (lineNumber >= maxLines) {
                return;
            }
            line = word;
        } else {
            line = candidate;
        }
    }
    if (!line.empty() && lineNumber < maxLines) {
        drawText(line, x, y + lineNumber * lineHeight, font, color);
    }
}

void renderTextEllipsized(SDL_Renderer* renderer, TTF_Font* font,
                          const std::string& text, int x, int y,
                          int maxWidth, SDL_Color color) {
    if (renderer == nullptr || font == nullptr || text.empty() || maxWidth <= 0) {
        return;
    }

    std::string visible = text;
    int width = 0;
    if (TTF_SizeUTF8(font, visible.c_str(), &width, nullptr) != 0) {
        return;
    }
    if (width > maxWidth) {
        constexpr char kEllipsis[] = "...";
        int ellipsisWidth = 0;
        if (TTF_SizeUTF8(font, kEllipsis, &ellipsisWidth, nullptr) != 0 ||
            ellipsisWidth > maxWidth) {
            return;
        }
        visible.clear();
        std::size_t offset = 0;
        while (offset < text.size()) {
            const unsigned char first =
                static_cast<unsigned char>(text[offset]);
            std::size_t length = 1;
            if ((first & 0xE0) == 0xC0) {
                length = 2;
            } else if ((first & 0xF0) == 0xE0) {
                length = 3;
            } else if ((first & 0xF8) == 0xF0) {
                length = 4;
            }
            if (offset + length > text.size()) {
                length = 1;
            }
            const std::string candidate =
                text.substr(0, offset + length) + kEllipsis;
            int candidateWidth = 0;
            if (TTF_SizeUTF8(font, candidate.c_str(), &candidateWidth, nullptr) != 0 ||
                candidateWidth > maxWidth) {
                break;
            }
            visible = candidate;
            offset += length;
        }
    }

    const std::string key = cacheKey(visible, font, color);
    SDL_Texture* texture = nullptr;
    const auto cached = gTextCache.find(key);
    if (cached != gTextCache.end()) {
        texture = cached->second;
    } else {
        SDL_Surface* surface =
            TTF_RenderUTF8_Blended(font, visible.c_str(), color);
        if (surface == nullptr) {
            return;
        }
        texture = SDL_CreateTextureFromSurface(renderer, surface);
        const int textureWidth = surface->w;
        const int textureHeight = surface->h;
        SDL_FreeSurface(surface);
        if (texture == nullptr) {
            return;
        }
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        if (gTextCache.size() >= 512) {
            for (auto& item : gTextCache) {
                SDL_DestroyTexture(item.second);
            }
            gTextCache.clear();
        }
        gTextCache.emplace(key, texture);
        const SDL_Rect destination{x, y, std::min(textureWidth, maxWidth),
                                   textureHeight};
        SDL_RenderCopy(renderer, texture, nullptr, &destination);
        return;
    }

    int textureWidth = 0;
    int textureHeight = 0;
    SDL_QueryTexture(texture, nullptr, nullptr, &textureWidth, &textureHeight);
    const SDL_Rect destination{x, y, std::min(textureWidth, maxWidth),
                               textureHeight};
    SDL_RenderCopy(renderer, texture, nullptr, &destination);
}

void Interface::render(const State& state) {
    if (renderer_ == nullptr) {
        return;
    }

    fillRect(0, 0, kScreenWidth, kScreenHeight, kBackground);
    fillRect(0, 0, kScreenWidth, kHeaderHeight, kHeader);
    fillRect(0, 0, 8, kHeaderHeight, kOrange);
    renderTextEllipsized(renderer_, titleFont_, "FC27 GEMINI PATCHER",
                         20, 7, 330, kWhite);
    renderTextEllipsized(renderer_, captionFont_, "Gerador de Mods com IA",
                         22, 36, 328, kMuted);

    const SDL_Color wifiColor = state.wifiOnline ? kGreen : kRed;
    fillRect(370, 25, 10, 10, wifiColor);
    renderTextEllipsized(renderer_, captionFont_, state.wifiStatus,
                         388, 19, 140, wifiColor);
    const SDL_Color apiColor = state.apiConfigured ? kGreen : kOrange;
    fillRect(545, 25, 10, 10, apiColor);
    renderTextEllipsized(renderer_, captionFont_,
                         state.apiConfigured ? "API CONFIGURADA" : "API PENDENTE",
                         563, 19, 162, apiColor);
    renderTextEllipsized(renderer_, captionFont_,
                         "PATCH ATIVO: " +
                             (state.activePatch.empty() ? "Nenhum"
                                                        : state.activePatch),
                         740, 7, 330, kMuted);
    const std::string gameTitle = state.detectedGameName.empty()
        ? state.titleId : state.detectedGameName + " | " + state.titleId;
    renderTextEllipsized(renderer_, captionFont_, gameTitle,
                         740, 31, 330, kWhite);
    renderTextEllipsized(renderer_, captionFont_, "BATERIA",
                         1095, 7, 165, kMuted);
    renderTextEllipsized(renderer_, captionFont_,
                         state.battery.empty() ? "--" : state.battery,
                         1095, 31, 165, kWhite);

    fillRect(0, kHeaderHeight, kSidebarWidth, kContentBottom - kHeaderHeight,
             kSidebar);
    const Page pages[] = {Page::Generate, Page::Presets, Page::Library, Page::Settings};
    const char* descriptions[] = {
        "Crie um patch com IA",
        "Comece com uma ideia pronta",
        "Ative e organize seus patches",
        "Rede, jogo e certificados"
    };
    for (std::size_t index = 0; index < 4; ++index) {
        const int y = 88 + static_cast<int>(index) * 92;
        const bool selected = pages[index] == state.page ||
            (state.page == Page::GamePicker && pages[index] == Page::Settings);
        fillRect(16, y, 278, 76, selected ? kCardSelected : kSidebar);
        if (selected) {
            fillRect(16, y, 4, 76, kOrange);
            if (state.sidebarFocus) {
                SDL_SetRenderDrawColor(renderer_, 245, 247, 250, 210);
                const SDL_Rect outline{16, y, 278, 76};
                SDL_RenderDrawRect(renderer_, &outline);
            }
            fillRect(26, y + 16, 40, 40, kOrange);
        } else {
            fillRect(26, y + 16, 40, 40, kPanel);
        }
        drawText(std::to_string(index + 1), 41, y + 24, bodyFont_, kWhite);
        renderTextEllipsized(renderer_, bodyFont_, pageName(pages[index]),
                             78, y + 10, 205, selected ? kWhite : kMuted);
        renderTextEllipsized(renderer_, sidebarFont_, descriptions[index],
                             78, y + 43, 215, kMuted);
    }
    fillRect(20, 472, 270, 1, SDL_Color{51, 57, 68, 255});
    drawText("PATCH ATIVO", 28, 490, captionFont_, kMuted);
    renderTextEllipsized(renderer_, captionFont_,
                         state.activePatch.empty() ? "Nenhum" : state.activePatch,
                         28, 516, 255, kOrange);
    drawText("LayeredFS", 28, 565, captionFont_, kBlue);
    renderTextEllipsized(renderer_, sidebarFont_, "Atmosphere / contents",
                         28, 592, 260, kMuted);

    const int contentX = kSidebarWidth;
    const int contentWidth = kScreenWidth - kSidebarWidth;
    fillRect(contentX, kContentBottom, contentWidth, kFooterHeight, kFooter);
    if (!state.toastMessage.empty()) {
        fillRect(330, 66, 930, 30,
                 state.toastSuccess ? SDL_Color{29, 75, 50, 255}
                                    : SDL_Color{43, 52, 62, 255});
        fillRect(330, 66, 4, 30,
                 state.toastSuccess ? kGreen : kOrange);
        renderTextEllipsized(renderer_, captionFont_, state.toastMessage,
                             344, 71, 900,
                             state.toastSuccess ? kGreen : kWhite);
    }
    renderTextEllipsized(renderer_, titleFont_, state.pageTitle,
                         330, 105, 690, kWhite);
    renderTextEllipsized(renderer_, captionFont_, state.pageDescription,
                         332, 140, 700, kMuted);
    renderTextEllipsized(renderer_, captionFont_,
                         state.countLabel.empty()
                             ? std::to_string(state.cards.size()) + " ITENS"
                             : state.countLabel,
                         1082, 111, 178, kBlue);

    const int cardX = 330;
    const int cardY = 180;
    const int cardWidth = 930;
    const int cardHeight = 92;
    const int cardGap = 10;
    const std::size_t visibleCards = std::min<std::size_t>(
        state.cards.size(), static_cast<std::size_t>((kContentBottom - cardY - 12) /
                                                     (cardHeight + cardGap)));
    std::size_t firstCard = 0;
    if (state.selectedCard >= visibleCards && visibleCards != 0) {
        firstCard = state.selectedCard - visibleCards + 1;
    }
    for (std::size_t row = 0; row < visibleCards; ++row) {
        const std::size_t index = firstCard + row;
        const int y = cardY + static_cast<int>(row) * (cardHeight + cardGap);
        const bool selected = index == state.selectedCard;
        fillRect(cardX, y, cardWidth, cardHeight,
                 state.cards[index].danger
                     ? (selected ? SDL_Color{142, 25, 25, 255} : kDanger)
                     : (selected ? kCardSelected : kCard));
        if (state.cards[index].danger) {
            SDL_SetRenderDrawColor(renderer_, kDangerBorder.r,
                                   kDangerBorder.g, kDangerBorder.b,
                                   kDangerBorder.a);
            const SDL_Rect outline{cardX, y, cardWidth, cardHeight};
            SDL_RenderDrawRect(renderer_, &outline);
        }
        if (selected) {
            fillRect(cardX, y, 5, cardHeight, kOrange);
            if (!state.sidebarFocus) {
                SDL_SetRenderDrawColor(renderer_, 255, 87, 34, 120);
                const SDL_Rect outline{cardX, y, cardWidth, cardHeight};
                SDL_RenderDrawRect(renderer_, &outline);
            }
        }
        renderTextEllipsized(renderer_, bodyFont_, state.cards[index].title,
                             cardX + 22, y + 12, cardWidth - 200,
                             selected ? kWhite : kMuted);
        renderTextEllipsized(renderer_, captionFont_,
                             state.cards[index].description,
                             cardX + 22, y + 50, cardWidth - 200, kMuted);
        const std::string& badge = state.cards[index].badge;
        SDL_Color badgeColor = kBlue;
        if (badge == "ATIVO NO JOGO") {
            badgeColor = kGreen;
        } else if (badge == "ANTI-BUG" || state.cards[index].danger) {
            badgeColor = kDangerBorder;
        } else if (badge == "CONFIGURAR") {
            badgeColor = kOrange;
        }
        fillRect(cardX + cardWidth - 174, y + 31, 154, 30, SDL_Color{39, 49, 61, 255});
        renderTextEllipsized(renderer_, captionFont_, badge,
                             cardX + cardWidth - 163, y + 37, 136, badgeColor);
    }
    if (state.cards.empty()) {
        drawText("Nenhum item para exibir.", cardX + 24, cardY + 28,
                 bodyFont_, kMuted);
    }
    if (!state.notice.empty()) {
        fillRect(330, kContentBottom - 37, 930, 27, SDL_Color{33, 39, 49, 255});
        renderTextEllipsized(renderer_, captionFont_, state.notice,
                             342, kContentBottom - 33, 900, kOrange);
    }

    fillRect(0, kScreenHeight - kFooterHeight, kScreenWidth, kFooterHeight, kFooter);
    fillRect(0, kScreenHeight - kFooterHeight, kScreenWidth, 1,
             SDL_Color{46, 51, 61, 255});
    renderTextEllipsized(renderer_, footerFont_, state.footer,
                         28, kScreenHeight - 32, 1224, kWhite);

    if (state.webSetupActive) {
        fillRect(0, 0, kScreenWidth, kScreenHeight, SDL_Color{0, 0, 0, 190});
        const int modalX = 210;
        const int modalY = 78;
        const int modalWidth = 860;
        const int modalHeight = 560;
        fillRect(modalX, modalY, modalWidth, modalHeight, kPanel);
        fillRect(modalX, modalY, modalWidth, 5, kOrange);
        drawText("Configurar API Key pelo celular", modalX + 30,
                 modalY + 20, titleFont_, kWhite);
        qr_code::renderQRCode(renderer_, state.webSetupUrl,
                              modalX + 185, modalY + 310, 270);
        drawText("1. Escaneie e aceite HTTPS somente apos conferir",
                 modalX + 390, modalY + 96, captionFont_, kMuted);
        drawText("a impressao digital abaixo no Switch.",
                 modalX + 390, modalY + 120, captionFont_, kMuted);
        const std::size_t tokenStart = state.webSetupUrl.find("/?t=");
        const std::size_t urlSplit = tokenStart == std::string::npos
            ? state.webSetupUrl.size() : tokenStart + 1;
        drawText(state.webSetupUrl.substr(0, urlSplit),
                 modalX + 25, modalY + 438, captionFont_, kBlue);
        drawText(state.webSetupUrl.substr(urlSplit),
                 modalX + 25, modalY + 459, captionFont_, kBlue);
        drawText("SHA-256 do certificado:", modalX + 390, modalY + 210,
                 captionFont_, kMuted);
        const std::size_t fingerprintSplit =
            state.webSetupFingerprint.find(':', 47);
        if (fingerprintSplit == std::string::npos) {
            renderTextEllipsized(renderer_, captionFont_,
                                 state.webSetupFingerprint,
                                 modalX + 390, modalY + 237, 430, kWhite);
        } else {
            drawText(state.webSetupFingerprint.substr(0, fingerprintSplit),
                     modalX + 390, modalY + 237, captionFont_, kWhite);
            drawText(state.webSetupFingerprint.substr(fingerprintSplit + 1),
                     modalX + 390, modalY + 258, captionFont_, kWhite);
        }
        fillRect(modalX + 390, modalY + 340, 420, 1,
                 SDL_Color{66, 75, 88, 255});
        drawWrapped(state.webSetupStatus, modalX + 390, modalY + 360,
                    420, 3, captionFont_, kOrange);
        drawText("[B] Cancelar e fechar o servidor",
                 modalX + 30, modalY + modalHeight - 42,
                 captionFont_, kWhite);
    } else if (state.loading || !state.modalTitle.empty()) {
        fillRect(0, 0, kScreenWidth, kScreenHeight, SDL_Color{0, 0, 0, 176});
        const int modalX = 300;
        const int modalY = state.loading ? 245 : 170;
        const int modalWidth = 680;
        const int modalHeight = state.loading ? 220 : 380;
        fillRect(modalX, modalY, modalWidth, modalHeight, kPanel);
        fillRect(modalX, modalY, modalWidth, 5, kOrange);
        drawText(state.loading ? "Gerando patch com Gemini AI..." : state.modalTitle,
                 modalX + 32, modalY + 28, titleFont_, kWhite);
        if (state.loading) {
            const int dotCount = 1 + static_cast<int>((SDL_GetTicks() / 360) % 3);
            std::string dots(static_cast<std::size_t>(dotCount), '.');
            drawText("Aguarde; a requisicao segura esta em andamento" + dots,
                     modalX + 34, modalY + 98, bodyFont_, kMuted);
            fillRect(modalX + 34, modalY + 158, 612, 4, SDL_Color{49, 56, 67, 255});
            const int progress = 80 + static_cast<int>((SDL_GetTicks() / 12) % 500);
            fillRect(modalX + 34, modalY + 158, progress, 4, kOrange);
        } else {
            const std::vector<std::string> lines = splitLines(state.modalBody);
            constexpr std::size_t kVisibleModalLines = 11;
            const std::size_t first = std::min(state.modalScroll, lines.size());
            const std::size_t last = std::min(lines.size(), first + kVisibleModalLines);
            int y = modalY + 82;
            for (std::size_t index = first; index < last; ++index) {
                drawWrapped(lines[index], modalX + 34, y, modalWidth - 68,
                            2, captionFont_, kMuted);
                y += 24;
            }
            drawText("D-Pad: rolar     [B] Fechar", modalX + 34,
                     modalY + modalHeight - 38, captionFont_, kOrange);
        }
    }

    SDL_RenderPresent(renderer_);
}

void Interface::shutdown() {
    for (auto& item : gTextCache) {
        SDL_DestroyTexture(item.second);
    }
    gTextCache.clear();
    if (titleFont_ != nullptr) {
        TTF_CloseFont(titleFont_);
        titleFont_ = nullptr;
    }
    if (bodyFont_ != nullptr) {
        TTF_CloseFont(bodyFont_);
        bodyFont_ = nullptr;
    }
    if (captionFont_ != nullptr) {
        TTF_CloseFont(captionFont_);
        captionFont_ = nullptr;
    }
    if (sidebarFont_ != nullptr) {
        TTF_CloseFont(sidebarFont_);
        sidebarFont_ = nullptr;
    }
    if (footerFont_ != nullptr) {
        TTF_CloseFont(footerFont_);
        footerFont_ = nullptr;
    }
    if (renderer_ != nullptr) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (ttfReady_) {
        TTF_Quit();
        ttfReady_ = false;
    }
    if (plReady_) {
        plExit();
        plReady_ = false;
    }
    if (sdlReady_) {
        SDL_Quit();
        sdlReady_ = false;
    }
}

}  // namespace graphical_ui
