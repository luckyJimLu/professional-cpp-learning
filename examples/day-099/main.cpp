#include <iostream>
#include <string_view>

// 单文件模拟模块接口边界：只把稳定的公开契约暴露在对外命名空间中，
// 内部实现细节收敛在匿名命名空间（等价于模块内未导出实体 / module :private;）。
namespace modem::api {

struct FrameSummary {
    std::string_view tag;
    std::size_t length{0U};
};

[[nodiscard]] FrameSummary ParseFrame(std::string_view raw) noexcept;

} // namespace modem::api

namespace {

// 等价于模块内未导出的内部辅助函数：调用方无法直接访问或污染全局符号
[[nodiscard]] std::string_view ExtractTag(std::string_view raw) noexcept {
    const auto sep = raw.find(':');
    return sep == std::string_view::npos ? raw : raw.substr(0U, sep);
}

} // namespace

namespace modem::api {

FrameSummary ParseFrame(std::string_view raw) noexcept {
    return FrameSummary{ExtractTag(raw), raw.size()};
}

} // namespace modem::api

int main() {
    const auto summary = modem::api::ParseFrame("AT+CSQ:20,99");
    std::cout << "tag=" << summary.tag << " len=" << summary.length << '\n';
}
