#include "fcitx5/surrounding_guard.h"
#include <cstdlib>
#include <iostream>
using unikey::fcitx_backend::matches_before_cursor;

int main() {
    const auto check = [](bool value) {
        if (!value) std::abort();
    };
    check(matches_before_cursor("你好 tiếng Việt", 8, 8, "tiếng"));
    check(matches_before_cursor("😀 tiếng Việt", 7, 7, "tiếng"));
    check(matches_before_cursor("a tiếng", 7, 7, "tiếng"));
    check(!matches_before_cursor("a tiếng", 7, 6, "tiếng"));
    check(!matches_before_cursor("a tiếng", 8, 8, "tiếng"));
    check(!matches_before_cursor("a tieng", 7, 7, "tiếng"));
    check(!matches_before_cursor("tiếng", 2, 2, "tiếng"));
    check(!matches_before_cursor("tiếng", 5, 5, ""));
    std::cout << "Fcitx5 surrounding text guard passed\n";
}
