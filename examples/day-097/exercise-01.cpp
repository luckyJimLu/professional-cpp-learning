#include <iostream>
#include <string_view>

class Frame {
public:
    virtual ~Frame() = default;
    [[nodiscard]] virtual std::string_view Summary() const noexcept = 0;
};

class ControlFrame final : public Frame {
public:
    explicit ControlFrame(int code) noexcept : code_(code) {}
    [[nodiscard]] std::string_view Summary() const noexcept override { return "ctrl"; }
    [[nodiscard]] int Code() const noexcept { return code_; }

private:
    int code_;
};

// TODO(exercise): 在尽量不向下转型的前提下，先考虑能否通过 Frame 的虚接口完成操作；
// 若必须区分具体子类型，对比 dynamic_cast 与虚方法分派的维护成本。
void Handle(const Frame& frame) {
    std::cout << "summary=" << frame.Summary() << '\n';
    if (const auto* ctrl = dynamic_cast<const ControlFrame*>(&frame)) {
        std::cout << "code=" << ctrl->Code() << '\n';
    }
}

int main() {
    const ControlFrame f{200};
    Handle(f);
}
