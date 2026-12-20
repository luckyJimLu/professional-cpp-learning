#include <iostream>
#include <string_view>

class ISensor {
public:
    virtual ~ISensor() = default;
    [[nodiscard]] virtual int ReadMillivolts() const noexcept = 0;
    [[nodiscard]] virtual std::string_view Label() const noexcept = 0;
};

class FixedSensor final : public ISensor {
public:
    explicit FixedSensor(int mv) noexcept : millivolts_(mv) {}
    [[nodiscard]] int ReadMillivolts() const noexcept override { return millivolts_; }
    [[nodiscard]] std::string_view Label() const noexcept override { return "fixed-adc"; }

private:
    int millivolts_;
};

// TODO(exercise): 新增一个 ClampedSensor 派生类，把读数钳位在 [0, 3300] mV 范围内，
// 并验证通过 const ISensor& 调用时无需修改 PrintReading。
void PrintReading(const ISensor& sensor) {
    std::cout << sensor.Label() << "=" << sensor.ReadMillivolts() << "mV\n";
}

int main() {
    const FixedSensor battery{3150};
    PrintReading(battery);
}
