#include <array>
#include <charconv>
#include <iostream>
#include <span>
#include <string>
#include <string_view>

#if __has_include(<spanstream>)
#include <spanstream>
#endif

int main() {
    constexpr std::string_view kRaw = "2048 OK";
#if defined(__cpp_lib_spanstream) && __cpp_lib_spanstream >= 202106L
    std::ispanstream in{std::span<const char>{kRaw.data(), kRaw.size()}};
    int code = 0;
    std::string status;
    in >> code >> status;
    std::cout << "mode=spanstream code=" << code << " status=" << status << '\n';
#else
    // 工具链未提供 <spanstream> 时，使用 <charconv> 同样实现零堆分配解析
    int code = 0;
    const auto sep = kRaw.find(' ');
    const auto res = std::from_chars(kRaw.data(), kRaw.data() + sep, code);
    const std::string_view status = kRaw.substr(sep + 1U);
    std::cout << "mode=from_chars ok=" << (res.ec == std::errc{})
              << " code=" << code << " status=" << status << '\n';
#endif
}
