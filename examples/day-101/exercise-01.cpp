#include <iostream>

// 用 constexpr 常量替代无类型 #define
inline constexpr unsigned kBaudRate = 115200U;
inline constexpr unsigned kFrameTimeoutMs = 250U;

template <typename T>
[[nodiscard]] constexpr T Square(T value) noexcept {
    return value * value;
}

// TODO(exercise): 验证 Square(++n) 只会对 n 自增一次，
// 并说明为什么调试器能看到 Square 和 kBaudRate 的符号与类型，而宏不行。
int main() {
    int n = 4;
    const int sq = Square(++n);
    std::cout << "n=" << n << " sq=" << sq
              << " baud=" << kBaudRate
              << " timeout_ms=" << kFrameTimeoutMs << '\n';
}
