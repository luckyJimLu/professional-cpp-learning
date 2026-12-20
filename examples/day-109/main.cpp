#include <iostream>
#include <limits>
#include <sstream>
#include <string>

// 从流中安全提取整数：失败时先 clear() 复位状态位，再 ignore() 丢弃当前行残留字符
bool TryReadInt(std::istream& in, int& out) {
    if (in >> out) {
        return true;
    }
    in.clear();
    in.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return false;
}

int main() {
    std::istringstream input{"abc\n42\n"};
    int value = 0;
    const bool first_ok = TryReadInt(input, value);
    const bool second_ok = TryReadInt(input, value);
    std::cout << "first_ok=" << first_ok
              << " second_ok=" << second_ok
              << " value=" << value << '\n';
}
