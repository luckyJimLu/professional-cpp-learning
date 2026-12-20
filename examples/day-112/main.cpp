#include <iostream>
#include <sstream>
#include <string>

// 使用 stringstream(binary | in | out) 演示双向流读写切换前的 seekp 同步铁律
// （真实磁盘文件同样使用 std::ios::in | std::ios::out | std::ios::binary）
int main() {
    std::stringstream fs{std::ios::in | std::ios::out | std::ios::binary};
    fs.write("ABCD", 4);

    // 写切读：先定位回起始位置再读取
    fs.seekg(0, std::ios::beg);
    char buf[4]{};
    const auto read_pos = fs.tellg();
    fs.read(buf, 4);

    // 读切写：必须显式 seekp 同步流位置，否则真实 fstream 上构成 UB
    fs.seekp(read_pos);
    fs.write("WXYZ", 4);

    std::cout << "before=" << std::string(buf, 4)
              << " after=" << fs.str() << '\n';
}
