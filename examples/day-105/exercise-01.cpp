#include <array>
#include <cstddef>
#include <iostream>

template <typename T, std::size_t Rows, std::size_t Cols>
struct FixedMatrix {
    std::array<T, Rows * Cols> data{};
    [[nodiscard]] constexpr std::size_t Size() const noexcept { return Rows * Cols; }
};

// TODO(exercise): 说明为什么 FixedMatrix<int, 2, 2> 和 FixedMatrix<int, 2, 3> 不能直接赋值，
// 以及在嵌入式场景下何时应使用 NTTP 固定尺寸、何时改用运行期尺寸。
int main() {
    FixedMatrix<int, 2U, 3U> m;
    std::cout << "elements=" << m.Size() << '\n';
}
