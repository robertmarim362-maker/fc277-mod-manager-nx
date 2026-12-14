#include "qr_code.hpp"

#include <SDL.h>

namespace qr_code {
namespace {

constexpr int kQuietZone = 4;

}  // namespace

void renderQRCode(SDL_Renderer* renderer, const std::string& text,
                  int centerX, int centerY, int sizePx) {
    if (renderer == nullptr || sizePx <= 0) {
        return;
    }
    Matrix modules;
    std::string error;
    if (!encodeByteV4L(text, modules, error)) {
        return;
    }

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    const SDL_Rect background{centerX - sizePx / 2, centerY - sizePx / 2,
                              sizePx, sizePx};
    SDL_RenderFillRect(renderer, &background);

    const int matrixSize = static_cast<int>(modules.size());
    const int totalModules = matrixSize + kQuietZone * 2;
    const int originX = background.x;
    const int originY = background.y;
    SDL_SetRenderDrawColor(renderer, 15, 18, 24, 255);
    for (int y = 0; y < matrixSize; ++y) {
        for (int x = 0; x < matrixSize; ++x) {
            if (!modules[static_cast<std::size_t>(y)]
                        [static_cast<std::size_t>(x)]) {
                continue;
            }
            const int left = originX +
                (x + kQuietZone) * sizePx / totalModules;
            const int top = originY +
                (y + kQuietZone) * sizePx / totalModules;
            const int right = originX +
                (x + kQuietZone + 1) * sizePx / totalModules;
            const int bottom = originY +
                (y + kQuietZone + 1) * sizePx / totalModules;
            const SDL_Rect module{left, top, right - left, bottom - top};
            SDL_RenderFillRect(renderer, &module);
        }
    }
}

}  // namespace qr_code
