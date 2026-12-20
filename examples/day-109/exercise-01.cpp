#include <iostream>
#include <sstream>
#include <string>

// TODO(exercise): 在 >> 读取整数后直接调用 std::getline 观察读到空行的问题，
// 并使用 std::ws 消除残留换行符后再读取整行文本。
int main() {
    std::istringstream input{"128\nAT+CSQ\n"};
    int baud = 0;
    std::string cmd;
    input >> baud;
    std::getline(input >> std::ws, cmd);
    std::cout << "baud=" << baud << " cmd=" << cmd << '\n';
}
