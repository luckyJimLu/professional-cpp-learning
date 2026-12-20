#include <iostream>

// inline 变量/函数可在多个翻译单元被重复包含而不违反 ODR
inline constexpr int kMaxRetries = 3;

inline int ComputeBackoffMs(int attempt) noexcept {
    return attempt <= 0 ? 10 : attempt * 20;
}

namespace {
[[nodiscard]] int LocalHelper(int n) noexcept {
    return n + 1;
}
} // namespace

// TODO(exercise): 说明把非 inline 普通函数定义放进头文件被两个 .cpp 包含时为何会在链接期失败，
// 以及 inline / 匿名命名空间 / 仅声明+单一 .cpp 定义三种解法的区别。
int main() {
    std::cout << "max_retries=" << kMaxRetries
              << " backoff=" << ComputeBackoffMs(LocalHelper(1)) << "ms\n";
}
