#include <iostream>
#include <string_view>

class BaseChannel {
public:
    virtual ~BaseChannel() = default;

    // 重载集合：演示派生类默认隐藏同名重载
    virtual void Write(int code) const { std::cout << "Base::Write(int)=" << code << '\n'; }
    virtual void Write(std::string_view text) const {
        std::cout << "Base::Write(sv)=" << text << '\n';
    }

    // 演示默认参数是静态绑定（编译期按静态类型决定），而函数体是动态绑定
    virtual int TimeoutMs(int value = 100) const noexcept { return value; }
};

class DerivedChannel final : public BaseChannel {
public:
    // 显式引入基类重载，避免 DerivedChannel 隐藏 BaseChannel::Write(std::string_view)
    using BaseChannel::Write;

    void Write(int code) const override {
        std::cout << "Derived::Write(int)=" << code << '\n';
    }

    // 故意保持与基类相同的默认参数（实践中建议避免在派生类修改默认参数）
    int TimeoutMs(int value = 250) const noexcept override { return value + 1; }
};

// 协变返回类型示例
class Packet {
public:
    virtual ~Packet() = default;
    [[nodiscard]] virtual std::string_view Kind() const noexcept { return "Packet"; }
    [[nodiscard]] virtual const Packet* Self() const noexcept { return this; }
};

class FramePacket final : public Packet {
public:
    [[nodiscard]] std::string_view Kind() const noexcept override { return "FramePacket"; }
    [[nodiscard]] const FramePacket* Self() const noexcept override { return this; }
};

int main() {
    DerivedChannel ch;
    ch.Write(7);
    ch.Write("AT");

    const BaseChannel& base_ref = ch;
    // 注意：通过 BaseChannel& 调用时，默认参数取自 BaseChannel(100)，函数体执行 DerivedChannel(+1) => 101
    std::cout << "via_base_timeout=" << base_ref.TimeoutMs()
              << " via_derived_timeout=" << ch.TimeoutMs() << '\n';

    const FramePacket frame;
    const FramePacket* self = frame.Self();
    std::cout << "covariant_kind=" << self->Kind() << '\n';
}
