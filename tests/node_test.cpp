#include "api/node.h"

#include <cassert>
#include <iostream>

int main() {
    Node a("node-a", Resource{.gpu = 8});
    Node b("node-b", Resource{.gpu = 8});
    Task worker("worker-0", "train", Resource{.gpu = 6});
    Task next("worker-1", "train", Resource{.gpu = 3});
    Task small("worker-2", "train", Resource{.gpu = 2});

    bool ok = a.allocate(worker);
    assert(ok && a.available().gpu == 2);
    assert(worker.status() == TaskStatus::Bound && worker.node_name() == "node-a");

    // 资源不足时，任务保持待调度，节点也不扣卡。
    ok = a.allocate(next);
    assert(!ok && a.available().gpu == 2);
    assert(next.status() == TaskStatus::Pending && next.node_name().empty());

    // 另一台节点不能重复绑定或撤销这个任务。
    ok = b.allocate(worker);
    assert(!ok && b.available().gpu == 8);
    ok = b.release(worker);
    assert(!ok && worker.node_name() == "node-a" && a.available().gpu == 2);

    Task duplicate("worker-0", "train", Resource{.gpu = 1});
    ok = a.allocate(duplicate);
    assert(!ok && duplicate.status() == TaskStatus::Pending && a.available().gpu == 2);

    ok = a.allocate(small);
    assert(ok && a.available().gpu == 0);
    ok = a.release(worker);
    assert(ok && a.available().gpu == 6);
    assert(worker.status() == TaskStatus::Pending && worker.node_name().empty());
    ok = a.release(worker);
    assert(!ok && a.available().gpu == 6 && small.status() == TaskStatus::Bound);

    // 撤销后可以改选另一台节点。
    ok = b.allocate(worker);
    assert(ok && b.available().gpu == 2 && worker.node_name() == "node-b");
    ok = a.release(small);
    assert(ok && a.available().gpu == 8);

    try {
        Node invalid("invalid", Resource{.gpu = -1});
        assert(false);
    } catch (const std::invalid_argument&) {
        // 负容量必须在创建节点时被拒绝。
    }

    std::cout << "Node 与 Task 分配、撤销测试通过\n";
}
