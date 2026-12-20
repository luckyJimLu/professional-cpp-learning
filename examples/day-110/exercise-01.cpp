#include <iostream>
#include <sstream>

// TODO(exercise): 在批处理场景中说明何时适合调用 std::cin.tie(nullptr) 解除绑定，
// 以及为什么错误流 std::cerr 默认开启 unitbuf。
int main() {
    std::ostringstream out;
    out << "event=boot\n" << "event=ready\n";
    out.flush();
    std::cout << "ready_len=" << out.str().size() << '\n';
}
