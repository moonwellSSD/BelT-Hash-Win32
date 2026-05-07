#include "file_utils.h"

#include <windows.h>
#include <cwctype>
#include <sstream>
#include <iomanip>
#include <algorithm>

// --------------------------------------------------------------------------
// Информация о файле: имя, размер, алгоритм
// --------------------------------------------------------------------------
std::wstring GetFileInfoStr(const std::wstring& path)
{
    HANDLE hf = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hf == INVALID_HANDLE_VALUE)
        return L"File not found";

    LARGE_INTEGER sz;
    GetFileSizeEx(hf, &sz);
    CloseHandle(hf);

    // Имя файла без пути
    size_t pos = path.find_last_of(L"\\/");
    std::wstring name = (pos != std::wstring::npos)
        ? path.substr(pos + 1)
        : path;

    double s = (double)sz.QuadPart;

    std::wstringstream ss;
    ss << L"File: " << name << L"   |   ";

    if (s < 1024.0)    ss << (long long)s << L" B";
    else if (s < 1048576.0) ss << std::fixed << std::setprecision(1) << s / 1024.0 << L" KB";
    else                    ss << std::fixed << std::setprecision(2) << s / 1048576.0 << L" MB";

    ss << L"   |   BelT-256";
    return ss.str();
}

// --------------------------------------------------------------------------
// Перевод строки к нижнему регистру
// --------------------------------------------------------------------------
std::wstring ToLowerCopy(std::wstring s)
{
    std::transform(s.begin(), s.end(), s.begin(), ::towlower);
    return s;
}