#include <iostream>

// 前向声明打破类间相互引用时的头文件循环依赖
class Session;

class Channel {
public:
    explicit Channel(int id) noexcept : id_(id) {}
    void Attach(Session* s) noexcept { session_ = s; }
    [[nodiscard]] int Id() const noexcept { return id_; }
    [[nodiscard]] bool HasSession() const noexcept { return session_ != nullptr; }

private:
    int id_;
    Session* session_{nullptr}; // 仅持有非拥有指针，声明处不需要 Session 完整定义
};

class Session {
public:
    explicit Session(Channel& ch) noexcept : channel_(ch) { ch.Attach(this); }
    [[nodiscard]] int ChannelId() const noexcept { return channel_.Id(); }

private:
    Channel& channel_;
};

// 内部链接：匿名命名空间内的辅助函数仅在当前翻译单元可见，不会引发 ODR 链接冲突
namespace {

constexpr int kDefaultChannelId = 3;

[[nodiscard]] bool IsValidId(int id) noexcept {
    return id >= 0;
}

} // namespace

int main() {
    Channel ch{kDefaultChannelId};
    Session session{ch};
    std::cout << "valid=" << IsValidId(ch.Id())
              << " attached=" << ch.HasSession()
              << " session_ch=" << session.ChannelId() << '\n';
}
