#include <iostream>

template <typename T>
class ValueCell {
public:
    explicit constexpr ValueCell(T v) noexcept : value_(v) {}
    [[nodiscard]] constexpr const T& Get() const noexcept { return value_; }
    void Set(T v) noexcept { value_ = v; }

private:
    T value_;
};

// TODO(exercise): 给 ValueCell 新增一个依赖 `operator+` 的 Combine(const ValueCell& other) 方法，
// 用一个不支持 `+` 的空结构体实例化 ValueCell 并验证“不调用 Combine 时仍能编译通过”。
int main() {
    ValueCell<int> cell{10};
    cell.Set(42);
    std::cout << "value=" << cell.Get() << '\n';
}
