#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MioQol::CharmTexts {

struct StaticGameString {
    char* data;
    std::uint32_t size;
    std::uint32_t isStatic;
};
static_assert(sizeof(StaticGameString) == 16);

const StaticGameString* Find(std::string_view key, bool simplifiedChinese);
std::size_t Count();

} // namespace MioQol::CharmTexts
