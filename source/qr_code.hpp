#pragma once

#include <string>
#include <vector>

struct SDL_Renderer;

namespace qr_code {

using Matrix = std::vector<std::vector<bool>>;

bool encodeByteV4L(const std::string& text, Matrix& modules,
                   std::string& error);
void renderQRCode(SDL_Renderer* renderer, const std::string& text,
                  int centerX, int centerY, int sizePx);

}  // namespace qr_code
