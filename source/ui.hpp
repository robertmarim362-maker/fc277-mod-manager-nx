#pragma once

#include <SDL.h>
#include <SDL_ttf.h>

#include <cstddef>
#include <string>
#include <vector>

namespace graphical_ui {

enum class Page {
    Generate,
    Presets,
    Library,
    Settings,
    GamePicker
};

struct Card {
    std::string title;
    std::string description;
    std::string badge;
    bool danger = false;
};

struct State {
    Page page = Page::Generate;
    std::string wifiStatus;
    bool wifiOnline = false;
    bool apiConfigured = false;
    std::string titleId;
    std::string detectedGameName;
    std::string battery;
    std::string activePatch;
    std::string pageTitle;
    std::string pageDescription;
    std::string countLabel;
    std::string footer;
    std::string notice;
    std::string toastMessage;
    bool toastSuccess = false;
    bool webSetupActive = false;
    std::string webSetupUrl;
    std::string webSetupFingerprint;
    std::string webSetupStatus;
    std::vector<Card> cards;
    std::size_t selectedCard = 0;
    bool sidebarFocus = false;
    bool loading = false;
    std::string modalTitle;
    std::string modalBody;
    std::size_t modalScroll = 0;
};

void renderTextEllipsized(SDL_Renderer* renderer, TTF_Font* font,
                          const std::string& text, int x, int y,
                          int maxWidth, SDL_Color color);

class Interface {
public:
    Interface() = default;
    ~Interface();

    Interface(const Interface&) = delete;
    Interface& operator=(const Interface&) = delete;

    bool initialize(std::string& error);
    void render(const State& state);
    void shutdown();

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* titleFont_ = nullptr;
    TTF_Font* bodyFont_ = nullptr;
    TTF_Font* captionFont_ = nullptr;
    TTF_Font* sidebarFont_ = nullptr;
    TTF_Font* footerFont_ = nullptr;
    bool sdlReady_ = false;
    bool ttfReady_ = false;
    bool plReady_ = false;

    void drawText(const std::string& text, int x, int y, TTF_Font* font,
                  SDL_Color color);
    void drawWrapped(const std::string& text, int x, int y, int maxWidth,
                     int maxLines, TTF_Font* font, SDL_Color color);
    void fillRect(int x, int y, int width, int height, SDL_Color color);
};

}  // namespace graphical_ui
