#include "Commands.h"
#include <windows.h>
#include <cwctype>

using namespace std;
namespace trace {
string utf8(const wstring& value) {
    if (value.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), int(value.size()), nullptr, 0,
                                nullptr, nullptr);
    if (!n) throw runtime_error("invalid UTF-16 text");
    string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), int(value.size()), out.data(), n, nullptr,
                        nullptr);
    return out;
}
wstring wide(const string& value) {
    if (value.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), int(value.size()), nullptr, 0);
    if (!n) throw runtime_error("invalid UTF-8 text");
    wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), int(value.size()), out.data(), n);
    return out;
}
wstring trim(const wstring& text) {
    auto a = text.find_first_not_of(L" \t\r\n　");
    if (a == wstring::npos) return {};
    return text.substr(a, text.find_last_not_of(L" \t\r\n　") - a + 1);
}
void require(bool test, const wchar_t* message) {
    if (!test) throw UserError(message);
}
wstring checked(const wstring& input, size_t lower, size_t upper, const wchar_t* error) {
    auto value = trim(input);
    require(value.size() >= lower && value.size() <= upper, error);
    for (wchar_t c : value)
        require(c >= 32 || (upper > 100 && (c == L'\r' || c == L'\n')), L"文本包含无法显示的控制字符");
    return value;
}
} // namespace trace
