#include <array>
#include <charconv>
#include <iostream>
#include <string_view>

// TODO(exercise): 把固定栈缓冲 char buf[32] 配合 std::to_chars 改成封装函数 FormatId(int id, buf)，
// 验证越界时返回失败而不是动态扩容。
int main() {
    std::array<char, 16> buf{};
    const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), 9001);
    const std::string_view out{buf.data(), static_cast<std::size_t>(res.ptr - buf.data())};
    std::cout << "ok=" << (res.ec == std::errc{}) << " formatted=" << out << '\n';
}
