#include <array>
#include <cstddef>
#include <iostream>
#include <string>

// 非类型模板参数 (NTTP) 把容量编码进类型，实现零堆分配固定缓冲区
template <typename T, std::size_t N>
class StaticRing {
public:
    static_assert(N > 0U, "capacity must be positive");

    [[nodiscard]] constexpr std::size_t Capacity() const noexcept { return N; }
    [[nodiscard]] bool Push(const T& item) noexcept {
        if (count_ >= N) return false;
        data_[count_++] = item;
        return true;
    }
    [[nodiscard]] std::size_t Size() const noexcept { return count_; }

private:
    std::array<T, N> data_{};
    std::size_t count_{0U};
};

// CTAD 与自定义推导指引：避免 Box{"AT"} 被推导为 Box<const char*>
template <typename T>
class Box {
public:
    explicit Box(T v) : value_(std::move(v)) {}
    [[nodiscard]] const T& Value() const noexcept { return value_; }

private:
    T value_;
};

Box(const char*) -> Box<std::string>;

int main() {
    StaticRing<int, 4U> ring;
    const bool ok = ring.Push(100);
    Box msg{"AT+CSQ"}; // 经由推导指引自动推导为 Box<std::string>
    std::cout << "cap=" << ring.Capacity()
              << " size=" << ring.Size()
              << " ok=" << ok
              << " msg=" << msg.Value() << '\n';
}
