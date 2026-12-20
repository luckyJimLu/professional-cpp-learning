#include <initializer_list>
#include <iostream>

// 类型安全的最小值聚合（替代 va_list）
[[nodiscard]] int MinOf(std::initializer_list<int> values) noexcept {
    if (values.size() == 0U) return 0;
    int best = *values.begin();
    for (const int v : values) {
        if (v < best) best = v;
    }
    return best;
}

template <typename... Args>
[[nodiscard]] constexpr std::size_t ArgCount(const Args&...) noexcept {
    return sizeof...(Args);
}

// TODO(exercise): 说明把 std::string 直接传入 C 风格 `...` 变参函数为何危险，
// 并使用折叠表达式实现一个 AllPositive(args...) 编译期/运行期辅助函数。
int main() {
    std::cout << "min=" << MinOf({14, 9, 27, 4, 18})
              << " arg_count=" << ArgCount("AT", 115200, true) << '\n';
}
