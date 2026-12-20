#include <initializer_list>
#include <iostream>
#include <string_view>

// 替代方案 1：同类型变参 -> std::initializer_list<T>（携带类型与精确长度）
[[nodiscard]] int Sum(std::initializer_list<int> values) noexcept {
    int total = 0;
    for (const int v : values) {
        total += v;
    }
    return total;
}

// 替代方案 2：异构类型变参 -> 可变参数模板 + C++17 折叠表达式（完全类型安全）
template <typename... Args>
void LogValues(std::string_view tag, const Args&... args) {
    std::cout << '[' << tag << "] ";
    ((std::cout << args << ' '), ...);
    std::cout << '\n';
}

int main() {
    std::cout << "sum=" << Sum({3, 7, 11, 21}) << '\n';
    LogValues("modem", "AT+CSQ", 20, true, 3.3);
}
