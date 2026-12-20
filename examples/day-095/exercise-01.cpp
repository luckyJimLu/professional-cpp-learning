#include <iostream>

class Loggable {
public:
    virtual ~Loggable() = default;
    virtual void Log(const char* msg) const { std::cout << "[log] " << msg << '\n'; }
};

class Resettable {
public:
    virtual ~Resettable() = default;
    virtual void Reset() noexcept = 0;
};

class ModemDevice final : public Loggable, public Resettable {
public:
    void Reset() noexcept override { ++reset_count_; }
    [[nodiscard]] unsigned ResetCount() const noexcept { return reset_count_; }

private:
    unsigned reset_count_{0U};
};

// TODO(exercise): 在派生类中新增一个同时拥有 Resettable 与另一个接口的组合方案，
// 对比“多重纯虚接口继承”与“成员组合”的对象大小和依赖关系。
int main() {
    ModemDevice modem;
    modem.Log("boot");
    modem.Reset();
    std::cout << "resets=" << modem.ResetCount() << '\n';
}
