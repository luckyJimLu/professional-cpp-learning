#include <iostream>
#include <memory>
#include <string_view>
#include <vector>

class ITransport {
public:
    virtual ~ITransport() = default;
    [[nodiscard]] virtual std::string_view Name() const noexcept = 0;
    [[nodiscard]] virtual bool Send(std::string_view payload) noexcept = 0;
};

class UartTransport final : public ITransport {
public:
    [[nodiscard]] std::string_view Name() const noexcept override { return "UART"; }
    [[nodiscard]] bool Send(std::string_view payload) noexcept override {
        bytes_sent_ += payload.size();
        return !payload.empty();
    }
    [[nodiscard]] std::size_t BytesSent() const noexcept { return bytes_sent_; }

private:
    std::size_t bytes_sent_{0U};
};

class LoopbackTransport final : public ITransport {
public:
    [[nodiscard]] std::string_view Name() const noexcept override { return "Loopback"; }
    [[nodiscard]] bool Send(std::string_view payload) noexcept override {
        last_len_ = payload.size();
        return true;
    }
    [[nodiscard]] std::size_t LastLen() const noexcept { return last_len_; }

private:
    std::size_t last_len_{0U};
};

bool SendFrame(ITransport& transport, std::string_view frame) noexcept {
    const bool ok = transport.Send(frame);
    std::cout << "transport=" << transport.Name()
              << " len=" << frame.size()
              << " ok=" << ok << '\n';
    return ok;
}

int main() {
    std::vector<std::unique_ptr<ITransport>> transports;
    transports.push_back(std::make_unique<UartTransport>());
    transports.push_back(std::make_unique<LoopbackTransport>());

    int success_count = 0;
    for (const auto& t : transports) {
        if (SendFrame(*t, "AT+CSQ")) {
            ++success_count;
        }
    }
    std::cout << "total_ok=" << success_count << '\n';
}
