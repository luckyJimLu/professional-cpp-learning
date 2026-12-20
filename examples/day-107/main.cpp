#include <iostream>
#include <string_view>
#include <vector>

// 函数模板：优先用普通函数重载而非函数模板特化
template <typename T>
[[nodiscard]] const T& PickLarger(const T& a, const T& b) noexcept {
    return a < b ? b : a;
}

// 非模板普通函数重载：匹配度相同时编译器优先选中它
[[nodiscard]] std::string_view PickLarger(std::string_view a, std::string_view b) noexcept {
    std::cout << "[non-template] ";
    return a.size() < b.size() ? b : a;
}

// decltype(auto) 精确保留引用，避免 `auto` 退化为按值拷贝
template <typename Container>
[[nodiscard]] decltype(auto) FirstElement(Container& c) {
    return c.front();
}

// C++20 简写函数模板语法（两个 auto 代表独立类型参数）
[[nodiscard]] constexpr auto AddMixed(const auto& a, const auto& b) noexcept {
    return a + b;
}

int main() {
    std::vector<int> values{10, 20, 30};
    FirstElement(values) = 99; // 若 FirstElement 返回 auto 则无法编译或只改副本

    std::cout << "int_max=" << PickLarger(3, 8)
              << " sv_pick=" << PickLarger(std::string_view{"AT"}, std::string_view{"AT+CSQ"})
              << " first=" << values.front()
              << " mixed=" << AddMixed(3, 2.5) << '\n';
}
