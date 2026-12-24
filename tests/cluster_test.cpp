#include "store/cluster.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", Resource{.gpu = 8});
    cluster.add_node("node-b", Resource{.gpu = 4});
    cluster.submit_job(JobSpec{
        .id = "train-01", .replicas = 2, .min_available = 1,
        .per_worker = Resource{.gpu = 4},
    });
    cluster.submit_job({"train-02", 1, 1, {4}});
    assert(cluster.activate_job_tasks("train-01"));
    assert(cluster.activate_job_tasks("train-02"));

    const Node& a = cluster.nodes().at("node-a");
    const Node& b = cluster.nodes().at("node-b");
    const Task& worker = cluster.jobs().at("train-01").tasks().at(0);

    // 同一个 Worker 不能同时占用两台节点。
    bool ok = cluster.allocate("train-01", 0, "node-a");
    assert(ok && worker.node_name() == "node-a" && a.available().gpu == 4);
    ok = cluster.allocate("train-01", 0, "node-b");
    assert(!ok && b.available().gpu == 4);

    // 重复注册不能清空已有的分配记录。
    ok = cluster.add_node("node-a", {16});
    assert(!ok && a.available().gpu == 4);
    ok = cluster.submit_job({"train-01", 1, 1, {1}});
    assert(!ok && worker.status() == TaskStatus::Bound);

    // 两个作业都有编号为 0 的 Worker，撤销一个不会影响另一个。
    ok = cluster.allocate("train-02", 0, "node-a");
    assert(ok && a.available().gpu == 0);
    ok = cluster.allocate("train-01", 1, "node-a");
    assert(!ok && cluster.jobs().at("train-01").tasks()[1].status() == TaskStatus::Pending);
    ok = cluster.release("train-01", 0);
    assert(ok && a.available().gpu == 4 && worker.status() == TaskStatus::Pending);
    ok = cluster.release("train-01", 0);
    assert(!ok && a.available().gpu == 4);
    ok = cluster.allocate("train-01", 0, "node-b");
    assert(ok && worker.node_name() == "node-b" && b.available().gpu == 0);

    ok = cluster.allocate("unknown", 0, "node-a");
    assert(!ok);
    ok = cluster.allocate("train-01", 2, "node-a");
    assert(!ok);
    ok = cluster.allocate("train-01", 1, "unknown");
    assert(!ok && cluster.nodes().size() == 2 && cluster.jobs().size() == 2);
    std::cout << "Cluster 跨节点分配、作业隔离与撤销测试通过\n";
}
