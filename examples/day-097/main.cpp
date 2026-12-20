#include <cstdint>
#include <iostream>

enum class DriverKind : std::uint8_t {
    Uart,
    Spi
};

class DriverBase {
public:
    virtual ~DriverBase() = default;
    [[nodiscard]] virtual DriverKind Kind() const noexcept = 0;
};

class UartDriver final : public DriverBase {
public:
    explicit UartDriver(unsigned baud) noexcept : baud_(baud) {}
    [[nodiscard]] DriverKind Kind() const noexcept override { return DriverKind::Uart; }
    [[nodiscard]] unsigned Baud() const noexcept { return baud_; }

private:
    unsigned baud_;
};

class SpiDriver final : public DriverBase {
public:
    explicit SpiDriver(unsigned hz) noexcept : clock_hz_(hz) {}
    [[nodiscard]] DriverKind Kind() const noexcept override { return DriverKind::Spi; }
    [[nodiscard]] unsigned ClockHz() const noexcept { return clock_hz_; }

private:
    unsigned clock_hz_;
};

// 1) 通用 C++：dynamic_cast 运行期安全向下转型（需开启 RTTI）
void InspectWithDynamicCast(const DriverBase& drv) {
    if (const auto* uart = dynamic_cast<const UartDriver*>(&drv)) {
        std::cout << "dynamic_cast uart baud=" << uart->Baud() << '\n';
    } else {
        std::cout << "dynamic_cast not uart\n";
    }
}

// 2) 零 RTTI 嵌入式替代：显式 Kind() 标签 + 受控 static_cast
void InspectWithoutRtti(const DriverBase& drv) {
    if (drv.Kind() == DriverKind::Uart) {
        const auto& uart = static_cast<const UartDriver&>(drv);
        std::cout << "tag uart baud=" << uart.Baud() << '\n';
    } else if (drv.Kind() == DriverKind::Spi) {
        const auto& spi = static_cast<const SpiDriver&>(drv);
        std::cout << "tag spi hz=" << spi.ClockHz() << '\n';
    }
}

int main() {
    const UartDriver uart{115200U};
    const SpiDriver spi{4000000U};
    InspectWithDynamicCast(uart);
    InspectWithDynamicCast(spi);
    InspectWithoutRtti(uart);
    InspectWithoutRtti(spi);
}
