#pragma once

#include <string>

// Возвращает строку вида:
//   "File: example.bin   |   1.23 MB   |   BelT-256"
std::wstring GetFileInfoStr(const std::wstring& path);

// Возвращает копию строки, приведённую к нижнему регистру
std::wstring ToLowerCopy(std::wstring s);