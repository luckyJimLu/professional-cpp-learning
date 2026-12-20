#include <cstddef>
#include <iostream>
#include <string_view>

// Chapter 10 收束：用抽象接口隔离变化轴，用组合复用内部计数策略，用 final 封闭叶子实现
class ILink {
public:
    virtual ~ILink() = default;
    [[nodiscard]] virtual std::string_view Name() const noexcept = 0;
    [[nodiscard]] virtual bool Transmit(std::string_view frame) noexcept = 0;
};

class TxStats {
public:
    void Record(std::size_t bytes) noexcept {
        ++frames_;
        bytes_ += bytes;
    }
    [[nodiscard]] std::size_t Frames() const noexcept { return frames_; }
    [[nodiscard]] std::size_t Bytes() const noexcept { return bytes_; }

private:
    std::size_t frames_{0U};
    std::size_t bytes_{0U};
};

class ModemLink final : public ILink {
public:
    [[nodiscard]] std::string_view Name() const noexcept override { return "ModemLink"; }
    [[nodiscard]] bool Transmit(std::string_view frame) noexcept override {
        if (frame.empty()) return false;
        stats_.Record(frame.size());
        return true;
    }
    [[nodiscard]] const TxStats& Stats() const noexcept { return stats_; }

private:
    TxStats stats_{}; // has-a 组合复用，而非 private 继承 TxStats
};

class TelemetrySession {
public:
    explicit TelemetrySession(ILink& link) noexcept : link_(link) {}
    [[nodiscard]] bool Publish(std::string_view payload) noexcept {
        return link_.Transmit(payload);
    }

private:
    ILink& link_; // required borrow：调用方保证 link 生命周期覆盖 session
};

int main() {
    ModemLink link;
    TelemetrySession session{link};
    const bool ok1 = session.Publish("AT+CSQ");
    const bool ok2 = session.Publish("");
    std::cout << "link=" << link.Name()
              << " ok1=" << ok1
              << " ok2=" << ok2
              << " frames=" << link.Stats().Frames()
              << " bytes=" << link.Stats().Bytes() << '\n';
}
