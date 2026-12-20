#include <filesystem>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

// TODO(exercise): 使用 fs::path::operator/ 安全拼接跨平台路径，
// 并说明为什么在常规“文件不存在”分支中优先使用 std::error_code 而非捕获 filesystem_error。
int main() {
    const fs::path log_path = fs::path{"var"} / "log" / "modem.log";
    std::error_code ec;
    const bool exists = fs::exists(log_path, ec);
    std::cout << "filename=" << log_path.filename().string()
              << " exists=" << exists
              << " ec=" << ec.value() << '\n';
}
