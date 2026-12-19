#pragma once

#include "core/charset_converter.h"
#include <cstddef>
#include <string>

namespace unikey::fcitx_backend {

// Cursor and anchor are Unicode character offsets, not UTF-8 byte offsets.
inline bool matches_before_cursor(const std::string& text, std::size_t cursor,
                                  std::size_t anchor, const std::string& expected) {
    if (cursor != anchor || expected.empty()) return false;
    const auto all = CharsetConverter::utf8_to_u32(text);
    const auto suffix = CharsetConverter::utf8_to_u32(expected);
    return cursor <= all.size() && cursor >= suffix.size() &&
           all.compare(cursor - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace unikey::fcitx_backend
