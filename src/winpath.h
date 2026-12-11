#pragma once

#ifdef _WIN32
#include <string>

namespace ww {

// A path as Windows' file functions take it: the program's UTF-8 as UTF-16, a lone surrogate kept
// (value.cpp); one of 248 characters or more made whole and given the \\?\ prefix (\\?\UNC\ for
// \\server\share), as Windows refuses a longer one without it (MAX_PATH, 260, less room for a
// file's name in a folder made). Shorter paths go as they are, so relative ones stay relative,
// unless `always`: for a walk down a tree, whose paths below grow from it.
std::wstring windowsFilePath(const std::string& utf8, bool always = false);

// The prefix taken off again, for a path Windows handed back (a folder's entries).
std::wstring withoutLongPrefix(const std::wstring& path);

}  // namespace ww
#endif
