#include "qr_code.hpp"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <iostream>

int main() {
    qr_code::Matrix modules;
    std::string error;
    assert(qr_code::encodeByteV4L("https://192.168.1.105:8080/?t=0123456789abcdef",
                                  modules, error));
    assert(modules.size() == 33);
    for (const std::vector<bool>& row : modules) {
        assert(row.size() == 33);
    }

    const auto finderIsValid = [&modules](int x, int y) {
        for (int dy = 0; dy < 7; ++dy) {
            for (int dx = 0; dx < 7; ++dx) {
                const int distance =
                    std::max(std::abs(dx - 3), std::abs(dy - 3));
                const bool expected = distance != 2;
                if (modules[static_cast<std::size_t>(y + dy)]
                           [static_cast<std::size_t>(x + dx)] != expected) {
                    return false;
                }
            }
        }
        return true;
    };
    assert(finderIsValid(0, 0));
    assert(finderIsValid(26, 0));
    assert(finderIsValid(0, 26));

    assert(qr_code::encodeByteV4L(std::string(78, 'a'), modules, error));
    assert(!qr_code::encodeByteV4L(std::string(79, 'a'), modules, error));
    assert(!error.empty());
    assert(qr_code::encodeByteV4L("retry", modules, error));
    assert(error.empty());
    std::cout << "QR Code encoder tests passed\n";
}
