#include <iostream>

class BasePolicy {
public:
    virtual ~BasePolicy() = default;

    // NVI (Non-Virtual Interface)：公有非虚入口控制流程，私有虚钩子由派生类重写
    void Execute() const {
        std::cout << "begin -> ";
        DoExecute();
        std::cout << " -> end\n";
    }

private:
    virtual void DoExecute() const = 0;
};

class RetryPolicy final : public BasePolicy {
private:
    void DoExecute() const override { std::cout << "retry-once"; }
};

// TODO(exercise): 在 BasePolicy 中增加一个 protected 前置校验或统计钩子，
// 说明为什么把虚钩子设为 private 可以防止派生类绕过 Execute 的固定流程。
int main() {
    const RetryPolicy policy;
    policy.Execute();
}
