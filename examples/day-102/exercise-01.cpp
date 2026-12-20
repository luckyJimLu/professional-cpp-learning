#include <iostream>

struct Counters {
    unsigned tx{0U};
    unsigned rx{0U};
};

// constinit 保证零运行期启动初始化开销
constinit Counters g_counters{};

Counters& GetCounters() noexcept {
    static Counters instance{};
    return instance;
}

// TODO(exercise): 说明为什么跨 .cpp 文件互相引用的全局非平凡对象会引发 SIOF，
// 以及在嵌入式无堆/早启动阶段，constinit 相比动态构造的局部 static 有什么额外优势。
int main() {
    ++g_counters.tx;
    ++GetCounters().rx;
    std::cout << "global_tx=" << g_counters.tx
              << " local_rx=" << GetCounters().rx << '\n';
}
