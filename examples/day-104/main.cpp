#include <array>
#include <cstddef>
#include <iostream>

// 类模板定义置于头/同一翻译单元内，编译器按需（选择性）实例化实际调用的成员
template <typename T>
class PairBox {
public:
    constexpr PairBox(T first, T second) noexcept : items_{first, second} {}

    [[nodiscard]] constexpr const T& First() const noexcept { return items_[0]; }
    [[nodiscard]] constexpr const T& Second() const noexcept { return items_[1]; }

    // 只有真正调用 IsOrdered() 时，编译器才会检查 T 是否支持 operator<=
    [[nodiscard]] constexpr bool IsOrdered() const noexcept { return items_[0] <= items_[1]; }

private:
    std::array<T, 2> items_;
};

struct NoOrder {
    int id{0};
};

int main() {
    constexpr PairBox<int> nums{3, 9};
    static_assert(nums.IsOrdered());

    // 未调用 IsOrdered()，因此即使 NoOrder 没有 operator<= 也能编译通过（选择性实例化）
    const PairBox<NoOrder> tags{NoOrder{1}, NoOrder{2}};
    std::cout << "ordered=" << nums.IsOrdered()
              << " first_id=" << tags.First().id
              << " second_id=" << tags.Second().id << '\n';
}
