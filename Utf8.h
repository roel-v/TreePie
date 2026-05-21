#pragma once

#include <string>

std::wstring Utf8ToWide(const std::string& text);
std::wstring Utf8ToWide(const char* text);
std::string WideToUtf8(const std::wstring& text);

#define U2W(text) Utf8ToWide(text)
#define W2U(text) WideToUtf8(text)
