#include <iostream>
#include <sstream>

// TODO(exercise): 说明为什么文本模式下按结构体字节偏移调用 seekg 容易在跨平台换行转换时错位，
// 以及为什么更新定长记录时必须先保存 tellg() 再在写前调用 seekp()。
int main() {
    std::stringstream bin{std::ios::in | std::ios::out | std::ios::binary};
    bin.write("12345678", 8);
    bin.seekg(4, std::ios::beg);
    char tail[4]{};
    bin.read(tail, 4);
    std::cout << "tail=" << tail[0] << tail[1] << tail[2] << tail[3] << '\n';
}
