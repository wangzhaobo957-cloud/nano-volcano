#include "scheduler/scheduler.h"
#include "controller/job_controller.h"

#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", Resource{.gpu = 4});
    JobController controller(cluster);
    controller.submit({"accepted", 4, 2, {2}}); // 最低需要 4 GPU
    controller.submit({"waiting", 4, 3, {2}});  // 最低需要 6 GPU
    assert(controller.sync() == 2);

    Scheduler scheduler(cluster);
    assert(scheduler.enqueue_once() == 1);
    assert(controller.sync() == 0);
    assert(cluster.pod_groups().at("accepted").phase() == PodGroupPhase::InQueue);
    assert(cluster.pod_groups().at("waiting").phase() == PodGroupPhase::Pending);
    assert(cluster.jobs().at("accepted").tasks()[0].status() == TaskStatus::Pending);
    assert(cluster.nodes().at("node-a").available().gpu == 4);

    // 没有新增资源时，等待中的 Job 仍然不会进入队列。
    assert(scheduler.enqueue_once() == 0);

    std::cout << "Enqueue 准入阶段测试通过\n";
}
