#include <iostream>
#include <string_view>

class IReadable {
public:
    virtual ~IReadable() = default;
    [[nodiscard]] virtual std::string_view Read() const noexcept = 0;
};

class IWritable {
public:
    virtual ~IWritable() = default;
    virtual void Write(std::string_view data) noexcept = 0;
};

// 正交纯虚接口多重继承：无数据成员重复，无菱形状态歧义
class UartEndpoint final : public IReadable, public IWritable {
public:
    [[nodiscard]] std::string_view Read() const noexcept override { return buffer_; }
    void Write(std::string_view data) noexcept override { buffer_ = data; }

private:
    std::string_view buffer_{"empty"};
};

// 虚继承示例：消除菱形继承中的重复基类子对象
struct DeviceBase {
    int id{0};
    explicit DeviceBase(int device_id) noexcept : id(device_id) {}
    virtual ~DeviceBase() = default;
};

struct RxUnit : virtual DeviceBase {
    explicit RxUnit(int device_id) noexcept : DeviceBase(device_id) {}
};

struct TxUnit : virtual DeviceBase {
    explicit TxUnit(int device_id) noexcept : DeviceBase(device_id) {}
};

struct Transceiver final : RxUnit, TxUnit {
    // 虚基类由最派生类 Transceiver 直接初始化，仅存在 1 份 DeviceBase 子对象
    explicit Transceiver(int device_id) noexcept
        : DeviceBase(device_id), RxUnit(device_id), TxUnit(device_id) {}
};

int main() {
    UartEndpoint ep;
    ep.Write("OK");
    IReadable& reader = ep;
    IWritable& writer = ep;
    writer.Write("AT");
    std::cout << "endpoint=" << reader.Read() << '\n';

    Transceiver trx{42};
    std::cout << "device_id=" << trx.id
              << " same_base=" << (static_cast<DeviceBase*>(static_cast<RxUnit*>(&trx)) ==
                                   static_cast<DeviceBase*>(static_cast<TxUnit*>(&trx)))
              << '\n';
}
