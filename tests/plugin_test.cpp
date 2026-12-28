#include "controller/job_controller.h"
#include "scheduler/scheduler.h"

#include <cassert>
#include <iostream>

class AlwaysReadyPlugin final : public JobReadyPlugin {
public:
    bool ready(const Job&, const PodGroup&, int ready_members) const override {
        return ready_members >= 1;
    }
};

class NeverReadyPlugin final : public JobReadyPlugin {
public:
    bool ready(const Job&, const PodGroup&, int) const override { return false; }
};

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {4});
    JobController controller(cluster);
    controller.submit({"train", 2, 2, {2}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    AllocateAction allocate;
    AlwaysReadyPlugin ready;
    Session accepted(cluster, &ready);
    allocate.execute(accepted);
    assert(accepted.result.bound_tasks == 1);
    assert(cluster.available_gpu() == 2);

    cluster.release("train", 0);
    NeverReadyPlugin blocked;
    Session rejected(cluster, &blocked);
    allocate.execute(rejected);
    assert(rejected.result.bound_tasks == 0);
    assert(rejected.result.rolled_back_tasks == 2);
    assert(cluster.available_gpu() == 4);

    std::cout << "Plugin 注入、替换和 Allocate 调用测试通过\n";
}
