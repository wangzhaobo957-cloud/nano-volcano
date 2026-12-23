#include "api/resource.h"

#include <cassert>
#include <iostream>

int main() {
    const Resource available{.gpu = 4};

    assert(available.fits(Resource{.gpu = 3}));   // 有余量
    assert(available.fits(Resource{.gpu = 4}));   // 刚好够
    assert(!available.fits(Resource{.gpu = 5}));  // 不够
    assert(available.fits(Resource{.gpu = 0}));   // 无需 GPU
    assert(!available.fits(Resource{.gpu = -1})); // 非法申请

    std::cout << "Resource::fits 的 5 个用例全部通过\n";
}
