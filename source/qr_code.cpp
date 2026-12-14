#include "qr_code.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace qr_code {
namespace {

constexpr int kVersion = 4;
constexpr int kSize = 17 + 4 * kVersion;
constexpr int kDataCodewords = 80;
constexpr int kErrorCodewords = 20;

std::uint8_t multiply(std::uint8_t left, std::uint8_t right) {
    unsigned int product = 0;
    for (unsigned int bit = 7; bit > 0; --bit) {
        product = (product << 1) ^ ((product >> 7) * 0x11D);
        product ^= ((right >> bit) & 1U) * left;
    }
    product = (product << 1) ^ ((product >> 7) * 0x11D);
    product ^= (right & 1U) * left;
    return static_cast<std::uint8_t>(product);
}

std::vector<std::uint8_t> reedSolomonDivisor(int degree) {
    std::vector<std::uint8_t> result(static_cast<std::size_t>(degree), 0);
    result.back() = 1;
    std::uint8_t root = 1;
    for (int index = 0; index < degree; ++index) {
        for (std::size_t coefficient = 0; coefficient < result.size();
             ++coefficient) {
            result[coefficient] = multiply(result[coefficient], root);
            if (coefficient + 1 < result.size()) {
                result[coefficient] ^= result[coefficient + 1];
            }
        }
        root = multiply(root, 2);
    }
    return result;
}

std::vector<std::uint8_t> reedSolomonRemainder(
    const std::vector<std::uint8_t>& data, int degree) {
    const std::vector<std::uint8_t> divisor = reedSolomonDivisor(degree);
    std::vector<std::uint8_t> result(static_cast<std::size_t>(degree), 0);
    for (std::uint8_t value : data) {
        const std::uint8_t factor = value ^ result.front();
        std::move(result.begin() + 1, result.end(), result.begin());
        result.back() = 0;
        for (std::size_t index = 0; index < result.size(); ++index) {
            result[index] ^= multiply(divisor[index], factor);
        }
    }
    return result;
}

void appendBits(std::vector<bool>& bits, unsigned int value, int count) {
    for (int index = count - 1; index >= 0; --index) {
        bits.push_back(((value >> index) & 1U) != 0);
    }
}

void setFunction(Matrix& modules, Matrix& function, int x, int y, bool dark) {
    modules[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = dark;
    function[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = true;
}

void drawFinder(Matrix& modules, Matrix& function, int centerX, int centerY) {
    for (int dy = -4; dy <= 4; ++dy) {
        for (int dx = -4; dx <= 4; ++dx) {
            const int x = centerX + dx;
            const int y = centerY + dy;
            if (x < 0 || x >= kSize || y < 0 || y >= kSize) {
                continue;
            }
            const int distance = std::max(std::abs(dx), std::abs(dy));
            setFunction(modules, function, x, y,
                        distance != 2 && distance != 4);
        }
    }
}

void drawAlignment(Matrix& modules, Matrix& function, int centerX, int centerY) {
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            const int distance = std::max(std::abs(dx), std::abs(dy));
            setFunction(modules, function, centerX + dx, centerY + dy,
                        distance != 1);
        }
    }
}

void drawFormatBits(Matrix& modules, Matrix& function) {
    constexpr int kFormatData = 0x08;
    int remainder = kFormatData;
    for (int index = 0; index < 10; ++index) {
        remainder = (remainder << 1) ^ ((remainder >> 9) * 0x537);
    }
    const int bits = ((kFormatData << 10) | remainder) ^ 0x5412;
    const auto bit = [bits](int index) {
        return ((bits >> index) & 1) != 0;
    };

    for (int index = 0; index <= 5; ++index) {
        setFunction(modules, function, 8, index, bit(index));
    }
    setFunction(modules, function, 8, 7, bit(6));
    setFunction(modules, function, 8, 8, bit(7));
    setFunction(modules, function, 7, 8, bit(8));
    for (int index = 9; index < 15; ++index) {
        setFunction(modules, function, 14 - index, 8, bit(index));
    }
    for (int index = 0; index < 8; ++index) {
        setFunction(modules, function, kSize - 1 - index, 8, bit(index));
    }
    for (int index = 8; index < 15; ++index) {
        setFunction(modules, function, 8, kSize - 15 + index, bit(index));
    }
    setFunction(modules, function, 8, kSize - 8, true);
}

}  // namespace

bool encodeByteV4L(const std::string& text, Matrix& modules,
                   std::string& error) {
    error.clear();
    if (text.empty() || text.size() > 78) {
        error = "O QR Code versao 4-L aceita de 1 a 78 bytes.";
        return false;
    }

    std::vector<bool> bits;
    bits.reserve(kDataCodewords * 8);
    appendBits(bits, 0x4, 4);
    appendBits(bits, static_cast<unsigned int>(text.size()), 8);
    for (unsigned char byte : text) {
        appendBits(bits, byte, 8);
    }
    const std::size_t capacity = kDataCodewords * 8;
    appendBits(bits, 0, static_cast<int>(
        std::min<std::size_t>(4, capacity - bits.size())));
    while (bits.size() % 8 != 0) {
        bits.push_back(false);
    }

    std::vector<std::uint8_t> data;
    data.reserve(kDataCodewords);
    for (std::size_t offset = 0; offset < bits.size(); offset += 8) {
        std::uint8_t value = 0;
        for (std::size_t bitIndex = 0; bitIndex < 8; ++bitIndex) {
            value = static_cast<std::uint8_t>(
                (value << 1) | (bits[offset + bitIndex] ? 1U : 0U));
        }
        data.push_back(value);
    }
    for (std::uint8_t pad = 0xEC; data.size() < kDataCodewords;
         pad = static_cast<std::uint8_t>(pad == 0xEC ? 0x11 : 0xEC)) {
        data.push_back(pad);
    }

    const std::vector<std::uint8_t> ecc =
        reedSolomonRemainder(data, kErrorCodewords);
    data.insert(data.end(), ecc.begin(), ecc.end());
    modules.assign(kSize, std::vector<bool>(kSize, false));
    Matrix function(kSize, std::vector<bool>(kSize, false));

    for (int index = 0; index < kSize; ++index) {
        const bool dark = index % 2 == 0;
        setFunction(modules, function, 6, index, dark);
        setFunction(modules, function, index, 6, dark);
    }
    drawFinder(modules, function, 3, 3);
    drawFinder(modules, function, kSize - 4, 3);
    drawFinder(modules, function, 3, kSize - 4);
    drawAlignment(modules, function, 26, 26);
    drawFormatBits(modules, function);

    std::size_t bitIndex = 0;
    bool upward = true;
    for (int right = kSize - 1; right >= 1; right -= 2) {
        if (right == 6) {
            --right;
        }
        for (int vertical = 0; vertical < kSize; ++vertical) {
            const int y = upward ? kSize - 1 - vertical : vertical;
            for (int column = 0; column < 2; ++column) {
                const int x = right - column;
                if (function[static_cast<std::size_t>(y)]
                            [static_cast<std::size_t>(x)]) {
                    continue;
                }
                bool dark = false;
                if (bitIndex < data.size() * 8) {
                    const std::uint8_t byte = data[bitIndex / 8];
                    dark = ((byte >> (7 - (bitIndex % 8))) & 1U) != 0;
                    ++bitIndex;
                }
                if ((x + y) % 2 == 0) {
                    dark = !dark;
                }
                modules[static_cast<std::size_t>(y)]
                       [static_cast<std::size_t>(x)] = dark;
            }
        }
        upward = !upward;
    }
    return true;
}

}  // namespace qr_code
