#include <iostream>
#include <string>

struct Config {
    std::string device_name;
    int timeout_ms;
};

// Construct On First Use：函数内局部 static 在 C++11 起线程安全，
// 彻底避免跨翻译单元的非局部静态变量初始化顺序灾难（SIOF）。
const Config& GetConfig() {
    static const Config kInstance{"modem0", 250};
    return kInstance;
}

// constinit（C++20）：强制变量在编译期完成常量初始化，同时允许运行期修改（非 const）
constinit int g_boot_stage = 0;

int main() {
    g_boot_stage = 2;
    const auto& cfg = GetConfig();
    std::cout << "device=" << cfg.device_name
              << " timeout_ms=" << cfg.timeout_ms
              << " boot_stage=" << g_boot_stage << '\n';
}
