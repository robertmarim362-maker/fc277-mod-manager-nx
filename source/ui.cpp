#include "ui.hpp"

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
constexpr int kSidebarWidth = 290;
constexpr int kFooterHeight = 48;
constexpr int kContentTop = kHeaderHeight;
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
const SDL_Color kPanel{24, 29, 37, 255};

std::map<std::string, SDL_Texture*> gTextCache;

const char* pageName(Page page) {
    switch (page) {
        case Page::Generate: return "Gerar Patch (IA)";
        case Page::Presets: return "Presets Rapidos";
        case Page::Library: return "Patches Salvos";
        case Page::Settings: return "Configuracoes";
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
    if (titleFont_ == nullptr || bodyFont_ == nullptr || captionFont_ == nullptr) {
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

void Interface::render(const State& state) {
    if (renderer_ == nullptr) {
        return;
    }

    fillRect(0, 0, kScreenWidth, kScreenHeight, kBackground);
    fillRect(0, 0, kScreenWidth, kHeaderHeight, kHeader);
    fillRect(0, 0, 8, kHeaderHeight, kOrange);
    drawText("FC27 GEMINI PATCHER", 28, 12, titleFont_, kWhite);
    drawText("Gerador de Mods com IA", 30, 38, captionFont_, kMuted);

    int statusX = 510;
    const SDL_Color wifiColor = state.wifiOnline ? kGreen : kRed;
    fillRect(statusX, 25, 10, 10, wifiColor);
    drawText(state.wifiStatus, statusX + 18, 19, captionFont_, wifiColor);
    statusX += 135;
    const SDL_Color apiColor = state.apiConfigured ? kGreen : kOrange;
    fillRect(statusX, 25, 10, 10, apiColor);
    drawText(state.apiConfigured ? "API CONFIGURADA" : "API PENDENTE",
             statusX + 18, 19, captionFont_, apiColor);
    statusX += 175;
    drawText("TITLE ID", statusX, 13, captionFont_, kMuted);
    drawText(state.titleId, statusX, 34, captionFont_, kWhite);
    statusX += 175;
    drawText("BATERIA", statusX, 13, captionFont_, kMuted);
    drawText(state.battery.empty() ? "--" : state.battery,
             statusX, 34, captionFont_, kWhite);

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
        const int y = 96 + static_cast<int>(index) * 92;
        const bool selected = pages[index] == state.page;
        fillRect(16, y, 258, 76, selected ? kCardSelected : kSidebar);
        if (selected) {
            fillRect(16, y, 4, 76, kOrange);
            if (state.sidebarFocus) {
                SDL_SetRenderDrawColor(renderer_, 245, 247, 250, 210);
                const SDL_Rect outline{16, y, 258, 76};
                SDL_RenderDrawRect(renderer_, &outline);
            }
            fillRect(26, y + 16, 40, 40, kOrange);
        } else {
            fillRect(26, y + 16, 40, 40, kPanel);
        }
        drawText(std::to_string(index + 1), 41, y + 24, bodyFont_, kWhite);
        drawText(pageName(pages[index]), 78, y + 14, bodyFont_,
                 selected ? kWhite : kMuted);
        drawText(descriptions[index], 78, y + 43, captionFont_, kMuted);
    }
    fillRect(20, 485, 250, 1, SDL_Color{51, 57, 68, 255});
    drawText("PATCH ATIVO", 28, 505, captionFont_, kMuted);
    drawWrapped(state.activePatch.empty() ? "Nenhum" : state.activePatch,
                28, 530, 230, 2, captionFont_, kOrange);
    drawText("LayeredFS", 28, 592, captionFont_, kBlue);
    drawText("Atmosphere / contents", 28, 614, captionFont_, kMuted);

    const int contentX = kSidebarWidth;
    const int contentWidth = kScreenWidth - kSidebarWidth;
    fillRect(contentX, kContentBottom, contentWidth, kFooterHeight, kFooter);
    drawText(state.pageTitle, 326, 90, titleFont_, kWhite);
    drawText(state.pageDescription, 328, 124, bodyFont_, kMuted);
    drawText(state.countLabel.empty()
                 ? std::to_string(state.cards.size()) + " ITENS"
                 : state.countLabel,
             1122, 101, captionFont_, kBlue);

    const int cardX = 320;
    const int cardY = 166;
    const int cardWidth = 930;
    const int cardHeight = 94;
    const int cardGap = 11;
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
                 selected ? kCardSelected : kCard);
        if (selected) {
            fillRect(cardX, y, 5, cardHeight, kOrange);
            if (!state.sidebarFocus) {
                SDL_SetRenderDrawColor(renderer_, 255, 87, 34, 120);
                const SDL_Rect outline{cardX, y, cardWidth, cardHeight};
                SDL_RenderDrawRect(renderer_, &outline);
            }
        }
        drawText(state.cards[index].title, cardX + 22, y + 14,
                 bodyFont_, selected ? kWhite : kMuted);
        drawWrapped(state.cards[index].description, cardX + 22, y + 48,
                    cardWidth - 250, 2, captionFont_, kMuted);
        const std::string& badge = state.cards[index].badge;
        SDL_Color badgeColor = kBlue;
        if (badge == "ATIVO NO JOGO") {
            badgeColor = kGreen;
        } else if (badge == "CONFIGURAR") {
            badgeColor = kOrange;
        }
        fillRect(cardX + cardWidth - 174, y + 31, 154, 30, SDL_Color{39, 49, 61, 255});
        drawText(badge, cardX + cardWidth - 163, y + 38, captionFont_, badgeColor);
    }
    if (state.cards.empty()) {
        drawText("Nenhum item para exibir.", cardX + 24, cardY + 28,
                 bodyFont_, kMuted);
    }
    if (!state.notice.empty()) {
        fillRect(320, kContentBottom - 37, 930, 27, SDL_Color{33, 39, 49, 255});
        drawText(state.notice, 332, kContentBottom - 33, captionFont_, kOrange);
    }

    fillRect(0, kScreenHeight - kFooterHeight, kScreenWidth, kFooterHeight, kFooter);
    fillRect(0, kScreenHeight - kFooterHeight, kScreenWidth, 1,
             SDL_Color{46, 51, 61, 255});
    drawText(state.footer, 28, kScreenHeight - 33, captionFont_, kWhite);

    if (state.loading || !state.modalTitle.empty()) {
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
