#include <concepts>
#include <iostream>

// C++20 具名 Concepts：把类型要求前置到模板接口边界
template <typename T>
concept Incrementable = requires(T x) {
    { ++x } -> std::same_as<T&>;
};

template <typename T>
concept Bidirectional = Incrementable<T> && requires(T x) {
    { --x } -> std::same_as<T&>;
};

// 约束包含（Constraint Subsumption）：Bidirectional 严格包含 Incrementable，
// 因此传入 int 时不会二义性，自动选中更特化的版本！
template <Incrementable T>
void DescribeStep(T&) {
    std::cout << "forward-only\n";
}

template <Bidirectional T>
void DescribeStep(T&) {
    std::cout << "bidirectional\n";
}

struct ForwardCounter {
    int n{0};
    ForwardCounter& operator++() noexcept {
        ++n;
        return *this;
    }
};

// 复合要求 + std::integral 约束
template <std::integral T>
[[nodiscard]] constexpr T ClampToNonNegative(T v) noexcept {
    return v < T{0} ? T{0} : v;
}

int main() {
    ForwardCounter fc{};
    int i = -5;
    DescribeStep(fc);
    DescribeStep(i);
    std::cout << "clamped=" << ClampToNonNegative(i) << '\n';
}
