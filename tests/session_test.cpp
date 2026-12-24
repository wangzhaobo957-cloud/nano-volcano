#include "controller/job_controller.h"
#include "scheduler/scheduler.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    JobController controller(cluster);
    Scheduler scheduler(cluster);
    cluster.add_node("a", {3});
    cluster.add_node("b", {1});
    controller.submit({"train", 2, 2, {2}});
    controller.sync();

    // 第一轮只完成准入。此时只有 PodGroup，尚无 Worker。
    auto first = scheduler.run_round();
    assert(first.enqueued_jobs == 1 && first.bound_tasks == 0);
    assert(first.rolled_back_tasks == 0 && cluster.jobs().at("train").tasks().empty());
    assert(cluster.pod_group("train")->phase() == PodGroupPhase::InQueue);

    controller.sync();
    assert(cluster.jobs().at("train").tasks().size() == 2);

    // 第二轮总量够，但 3+1 的布局只能放一个 Worker，撤销它。
    auto second = scheduler.run_round();
    assert(second.enqueued_jobs == 0 && second.bound_tasks == 0);
    assert(second.rolled_back_tasks == 1 && cluster.available_gpu() == 4);
    for (const auto& task : cluster.jobs().at("train").tasks()) {
        assert(task.status() == TaskStatus::Pending && task.node_name().empty());
    }

    // 第三轮既有新作业入队，也有老作业成功绑定。新作业等待 Controller。
    cluster.add_node("c", {2});
    controller.submit({"other", 1, 1, {1}});
    controller.sync();
    auto third = scheduler.run_round();
    assert(third.enqueued_jobs == 1 && third.bound_tasks == 2);
    assert(third.rolled_back_tasks == 0 && cluster.available_gpu() == 2);
    assert(cluster.jobs().at("other").tasks().empty());
    assert(cluster.jobs().at("train").tasks()[1].node_name() == "c");

    auto idle = scheduler.run_round();
    assert(idle.enqueued_jobs == 0 && idle.bound_tasks == 0 && idle.rolled_back_tasks == 0);
    assert(cluster.available_gpu() == 2);
    std::cout << "Session 跨轮准入、回滚、重新分配和统计重置测试通过\n";
}
