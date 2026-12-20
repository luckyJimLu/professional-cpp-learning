#include <iostream>
#include <vector>

// 对比：decltype(auto) 保留引用 vs auto 返回值拷贝
decltype(auto) AtRef(std::vector<int>& v, std::size_t idx) {
    return v[idx];
}

// TODO(exercise): 把 AddTwo(const auto& a, const auto& b) 改为严格要求两参同类型的模板，
// 并说明为什么两个 auto 形参会允许不同类型传入。
constexpr auto AddTwo(const auto& a, const auto& b) noexcept {
    return a + b;
}

int main() {
    std::vector<int> data{1, 2, 3};
    AtRef(data, 1U) = 22;
    std::cout << "data[1]=" << data[1] << " sum=" << AddTwo(5, 7) << '\n';
}
