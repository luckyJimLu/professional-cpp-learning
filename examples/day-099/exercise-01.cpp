#include <iostream>
#include <string_view>

// 模拟模块导出的稳定接口与内部不可见实现分离
namespace math_unit {

struct Stats {
    int sum{0};
    int count{0};
};

[[nodiscard]] constexpr Stats Accumulate(int a, int b) noexcept {
    return Stats{a + b, 2};
}

} // namespace math_unit

// TODO(exercise): 在匿名命名空间内新增一个 Clamp(int value, int lo, int hi) 辅助函数，
// 让对外可见的 API 只暴露一个干净的导出入口，并说明它如何映射到 C++20 的 export / module :private。
int main() {
    constexpr auto s = math_unit::Accumulate(12, 30);
    static_assert(s.sum == 42);
    std::cout << "sum=" << s.sum << " count=" << s.count << '\n';
}
