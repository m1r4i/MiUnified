#pragma once
#include <string>
#include <Windows.h>

inline std::wstring ToWString(const char* str)
{
    if (!str) return L"";

    int len = MultiByteToWideChar(CP_UTF8, 0, str, -1, nullptr, 0);
    std::wstring wstr(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str, -1, &wstr[0], len);
    return wstr;
}
inline std::string ToString(const wchar_t* wstr)
{
	if (!wstr) return "";

	int len = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
	std::string str(len, '\0');
	WideCharToMultiByte(CP_UTF8, 0, wstr, -1, &str[0], len, nullptr, nullptr);
	return str;
}
