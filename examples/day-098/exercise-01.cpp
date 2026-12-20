#include <iostream>

class BaseUnit {
public:
    virtual ~BaseUnit() = default;
    [[nodiscard]] virtual int Value() const noexcept = 0;
};

class ScaledUnit final : public BaseUnit {
public:
    explicit ScaledUnit(int raw) noexcept : raw_(raw) {}
    [[nodiscard]] int Value() const noexcept override { return raw_ * 2; }

private:
    int raw_;
};

// TODO(exercise): 在 Code Review 中检查：
// 1) 如果把 Print(const BaseUnit&) 误改成 Print(BaseUnit)，编译器会发生什么？
// 2) 如果去掉 ~BaseUnit() 的 virtual，通过 BaseUnit* delete 派生对象会带来什么风险？
void Print(const BaseUnit& unit) {
    std::cout << "value=" << unit.Value() << '\n';
}

int main() {
    const ScaledUnit u{21};
    Print(u);
}
