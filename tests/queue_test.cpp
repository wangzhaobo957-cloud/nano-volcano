#include "controller/job_controller.h"
#include "scheduler/scheduler.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {8});
    assert(cluster.create_queue({"team-a", {}, {2, 0, 0}, 1}));
    assert(cluster.create_queue({"team-b", {}, {6, 0, 0}, 2}));

    JobController controller(cluster);
    assert(controller.submit({"a-1", 1, 1, {2}, "team-a"}));
    assert(controller.submit({"b-1", 1, 1, {4}, "team-b"}));
    controller.sync();

    Scheduler scheduler(cluster);
    scheduler.run_round(); // Enqueue PodGroup
    controller.sync();     // InQueue 后激活 Task
    const auto first_allocate = scheduler.run_round();
    assert(first_allocate.bound_tasks == 2);
    assert(cluster.queues().at("team-a").allocated().gpu == 2);
    assert(cluster.queues().at("team-b").allocated().gpu == 4);
    assert(cluster.release("b-1", 0));
    assert(cluster.queues().at("team-b").allocated().gpu == 0);

    assert(controller.submit({"a-2", 1, 1, {2}, "team-a"}));
    controller.sync();
    scheduler.run_round();
    controller.sync();
    scheduler.run_round();
    assert(cluster.jobs().at("a-2").tasks()[0].status() == TaskStatus::Pending);
    assert(cluster.queues().at("team-a").allocated().gpu == 2);

    Cluster weighted_cluster;
    weighted_cluster.add_node("only-node", {4});
    assert(weighted_cluster.create_queue({"low", {}, {}, 1}));
    assert(weighted_cluster.create_queue({"high", {}, {}, 2}));
    JobController weighted_controller(weighted_cluster);
    weighted_controller.submit({"low-job", 1, 1, {4}, "low"});
    weighted_controller.submit({"high-job", 1, 1, {4}, "high"});
    weighted_controller.sync();
    Scheduler weighted_scheduler(weighted_cluster);
    weighted_scheduler.run_round();
    weighted_controller.sync();
    weighted_scheduler.run_round();
    assert(weighted_cluster.jobs().at("high-job").tasks()[0].status() == TaskStatus::Bound);
    assert(weighted_cluster.jobs().at("low-job").tasks()[0].status() == TaskStatus::Pending);

    std::cout << "Queue capability、资源记账和权重排序测试通过\n";
}
