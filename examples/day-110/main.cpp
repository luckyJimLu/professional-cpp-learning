#include <iostream>
#include <sstream>

int main() {
    std::ostringstream log;
    // 常规换行使用 '\n'，享受缓冲批处理而非每次 std::endl 强制 flush
    for (int i = 0; i < 3; ++i) {
        log << "line=" << i << '\n';
    }
    log.flush();

    // 展示 tie() 状态查询：std::cin 默认绑定到 &std::cout
    const bool cin_tied_to_cout = (std::cin.tie() == &std::cout);
    std::cout << "cin_tied_to_cout=" << cin_tied_to_cout
              << " bytes=" << log.str().size() << '\n';
}
