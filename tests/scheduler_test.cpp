#include "scheduler/scheduler.h"

#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", Resource{.gpu = 2});
    cluster.add_node("node-b", Resource{.gpu = 6});
    cluster.submit_job(JobSpec{
        .id = "train-01",
        .replicas = 2,
        .min_available = 2,
        .per_worker = Resource{.gpu = 4},
    });
    assert(cluster.activate_job_tasks("train-01"));

    Scheduler scheduler(cluster);
    std::size_t allocated = scheduler.run_once();

    // node-a 不足，worker-0 选择第一个满足条件的 node-b。
    assert(allocated == 1);
    const auto& job = cluster.jobs().at("train-01");
    assert(job.tasks()[0].status() == TaskStatus::Bound);
    assert(job.tasks()[0].node_name() == "node-b");
    assert(job.tasks()[1].status() == TaskStatus::Pending);
    assert(cluster.nodes().at("node-a").available().gpu == 2);
    assert(cluster.nodes().at("node-b").available().gpu == 2);

    // 没有新增资源时，第二轮不会重复分配已经 Bound 的 Task。
    allocated = scheduler.run_once();
    assert(allocated == 0);
    assert(cluster.nodes().at("node-b").available().gpu == 2);

    // 释放后，下一轮可以重新调度该 Task。
    assert(cluster.release("train-01", 0));
    allocated = scheduler.run_once();
    assert(allocated == 1);
    assert(cluster.jobs().at("train-01").tasks()[0].node_name() == "node-b");

    std::cout << "First Fit 调度测试通过\n";
}
