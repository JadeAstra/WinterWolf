// The text engine: what is known of each character for laying text out.
//
// The tables are made from Unicode's own data by tools/unicode/make_text.ww. A character's
// general category, combining class and canonical mappings are in unicode.h, which the rest of
// the runtime uses too.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "face.h"

namespace ww::text {

#include "text_unicode.inc"

// What a character is, of every property at once.
const CharacterKind& kindOf(uint32_t c);

// A script's four letters as a number ('Arab'), 0 for a character with none of its own: one no
// script lists, a mark that takes the script of what it is on, and what several scripts share.
uint32_t scriptOf(uint32_t c);

// The character drawn in place of `c` in right-to-left text ('(' for ')'), or `c`.
uint32_t mirrored(uint32_t c);

// A paired bracket: the other half in `other`. 1 for one that opens, 2 for one that closes, 0
// for a character that is neither.
int bracketOf(uint32_t c, uint32_t& other);

// Characters that take no room and draw nothing unless a font gives them a picture.
bool defaultIgnorable(uint32_t c);

// Where each cluster of a text starts (UAX #29, extended grapheme clusters): true at a
// character a caret may stand before. The first is always true.
std::vector<bool> clusterStarts(const std::u32string& text);

// -- Direction (UAX #9) --

// Which way a line runs when it does not say: by its first letter that has a direction.
enum class Direction : uint8_t { LeftToRight, RightToLeft, ByText };

// The level of each character: even ones run left to right, odd ones right to left. The
// text is one line or paragraph (a paragraph separator within it starts another). `base` is
// the paragraph's own direction, and becomes the level found where it is ByText.
std::vector<uint8_t> bidiLevels(const std::u32string& text, Direction base, uint8_t& baseLevel);

// Whether any character could make the text run otherwise than left to right.
bool needsBidi(const std::u32string& text);

// The order pieces of these levels are drawn in, left to right: their places in `levels`.
std::vector<int> visualOrder(const std::vector<uint8_t>& levels);

}  // namespace ww::text
