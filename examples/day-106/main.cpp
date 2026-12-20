#include <iostream>
#include <string>
#include <string_view>

// 主模板：按值存储通用类型
template <typename T>
class Slot {
public:
    explicit Slot(T value) : value_(std::move(value)) {}
    [[nodiscard]] const T& Get() const noexcept { return value_; }

private:
    T value_;
};

// 全特化：为 const char* 改为内部拥有 std::string，消除浅指针悬垂风险
// 注意：全特化是全新的独立类，不会自动继承主模板成员！
template <>
class Slot<const char*> {
public:
    explicit Slot(std::string_view text) : value_(text) {}
    [[nodiscard]] std::string_view Get() const noexcept { return value_; }

private:
    std::string value_;
};

// 继承模板：复用通用实现并扩展新能力
template <typename T>
class NamedSlot : public Slot<T> {
public:
    NamedSlot(std::string name, T value)
        : Slot<T>(std::move(value)), name_(std::move(name)) {}
    [[nodiscard]] const std::string& Name() const noexcept { return name_; }

private:
    std::string name_;
};

// 别名模板：简化常用组合
template <typename T>
using TaggedValue = NamedSlot<T>;

int main() {
    Slot<int> n{42};
    Slot<const char*> s{"AT+OK"};
    TaggedValue<double> voltage{"vbat", 3.3};
    std::cout << "n=" << n.Get()
              << " s=" << s.Get()
              << " " << voltage.Name() << '=' << voltage.Get() << '\n';
}
