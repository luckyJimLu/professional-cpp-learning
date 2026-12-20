#include <iostream>
#include <type_traits>

template <typename T>
struct IsPointerType : std::false_type {};

// 偏特化：匹配所有指针类型 T*
template <typename T>
struct IsPointerType<T*> : std::true_type {};

// TODO(exercise): 说明为什么“扩展新方法”应该用继承/组合而非模板特化，
// 并添加一个针对 const T* 的偏特化或说明它已被 T* 匹配。
int main() {
    static_assert(!IsPointerType<int>::value);
    static_assert(IsPointerType<int*>::value);
    std::cout << "int_ptr=" << IsPointerType<int*>::value
              << " int=" << IsPointerType<int>::value << '\n';
}
