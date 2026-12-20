#include <iostream>
#include <version>

#if __has_include(<optional>)
#include <optional>
constexpr bool kHasOptionalHeader = true;
#else
constexpr bool kHasOptionalHeader = false;
#endif

// 用 constexpr 函数模板取代危险的带参宏，避免重复求值与类型丢失
template <typename T>
[[nodiscard]] constexpr T MaxValue(T a, T b) noexcept {
    return a > b ? a : b;
}

int main() {
    int x = 5;
    // 若使用 #define MAX_VAL(a,b) ((a)>(b)?(a):(b))，传入 ++x 会被求值两次！
    const int best = MaxValue(++x, 4);
    std::cout << "x=" << x << " best=" << best
              << " has_optional=" << kHasOptionalHeader << '\n';

#if defined(__cpp_constexpr)
    std::cout << "cpp_constexpr=" << __cpp_constexpr << '\n';
#endif
}
