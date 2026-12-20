#include <concepts>
#include <iostream>
#include <string_view>

template <typename T>
concept HasName = requires(const T& obj) {
    { obj.Name() } -> std::convertible_to<std::string_view>;
};

struct SensorTag {
    [[nodiscard]] std::string_view Name() const noexcept { return "vbat-adc"; }
};

template <HasName T>
void PrintName(const T& item) {
    std::cout << "name=" << item.Name() << '\n';
}

// TODO(exercise): 新增一个不满足 HasName 的结构体并尝试传入 PrintName，
// 观察 C++20 Concepts 提供的精确诊断；然后比较它与无约束模板报错的可读性差异。
int main() {
    const SensorTag tag{};
    PrintName(tag);
}
