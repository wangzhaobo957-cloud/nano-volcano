#include "controller/job_controller.h"

#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    JobController controller(cluster);

    assert(controller.submit({"train", 2, 2, {2}}));
    assert(cluster.jobs().size() == 1);
    assert(cluster.pod_groups().empty());

    assert(controller.sync() == 1);
    assert(cluster.pod_groups().size() == 1);
    assert(cluster.pod_group("train")->phase() == PodGroupPhase::Pending);
    assert(cluster.pod_group("train")->min_member() == 2);
    assert(controller.sync() == 0);
    assert(!controller.submit({"train", 1, 1, {1}}));

    std::cout << "JobController 创建 PodGroup 测试通过\n";
}
