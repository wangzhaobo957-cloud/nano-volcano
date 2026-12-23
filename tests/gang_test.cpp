#include "scheduler/scheduler.h"

#include <cassert>
#include <iostream>

int main() {
    // 反例：逐个调度会留下一个占用 2 GPU 的半成品作业。
    Cluster first_fit_cluster;
    first_fit_cluster.add_node("node-a", Resource{.gpu = 2});
    first_fit_cluster.add_node("node-b", Resource{.gpu = 1});
    first_fit_cluster.submit_job({"gang-job", 2, 2, {2}});

    Scheduler first_fit(first_fit_cluster);
    assert(first_fit.run_once() == 1);
    const auto& partial_job = first_fit_cluster.jobs().at("gang-job");
    assert(partial_job.tasks()[0].status() == TaskStatus::Bound);
    assert(partial_job.tasks()[1].status() == TaskStatus::Pending);
    assert(first_fit_cluster.nodes().at("node-a").available().gpu == 0);

    // Gang 调度：最低成员数达不到时，临时分配全部撤销。
    Cluster gang_cluster;
    // 总 GPU 为 4，满足 Enqueue 的最低总资源判断，但只有 node-a 能放下一个 Task。
    gang_cluster.add_node("node-a", Resource{.gpu = 3});
    gang_cluster.add_node("node-b", Resource{.gpu = 1});
    gang_cluster.submit_job({"gang-job", 2, 2, {2}});

    Scheduler gang(gang_cluster);
    assert(gang.enqueue_once() == 1);
    assert(gang.run_once_gang() == 0);
    const auto& rejected = gang_cluster.jobs().at("gang-job");
    assert(rejected.tasks()[0].status() == TaskStatus::Pending);
    assert(rejected.tasks()[1].status() == TaskStatus::Pending);
    assert(gang_cluster.nodes().at("node-a").available().gpu == 3);

    // 资源足够时，达到 min_available 后才提交整组临时分配。
    Cluster ready_cluster;
    ready_cluster.add_node("node-a", Resource{.gpu = 2});
    ready_cluster.add_node("node-b", Resource{.gpu = 2});
    ready_cluster.submit_job({"ready-job", 2, 2, {2}});

    Scheduler ready(ready_cluster);
    assert(ready.enqueue_once() == 1);
    assert(ready.run_once_gang() == 2);
    const auto& ready_job = ready_cluster.jobs().at("ready-job");
    assert(ready_job.tasks()[0].status() == TaskStatus::Bound);
    assert(ready_job.tasks()[1].status() == TaskStatus::Bound);
    assert(ready_cluster.nodes().at("node-a").available().gpu == 0);
    assert(ready_cluster.nodes().at("node-b").available().gpu == 0);

    std::cout << "PodGroup Gang 调度与失败回滚测试通过\n";
}
