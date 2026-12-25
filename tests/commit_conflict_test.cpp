#include "controller/job_controller.h"
#include "scheduler/scheduler.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("a", {2});
    cluster.add_node("b", {2});
    JobController controller(cluster);
    controller.submit({"train", 2, 2, {2}});
    controller.submit({"other", 1, 1, {2}});
    controller.sync();
    Scheduler scheduler(cluster);
    scheduler.enqueue_once();
    controller.sync();

    Session session(cluster);
    Statement plan(session);
    assert(plan.allocate("train", 0, "a"));
    assert(plan.allocate("train", 1, "b"));
    assert(session.snapshot.available_gpu() == 0 && cluster.available_gpu() == 4);

    // 快照形成后，另一份作业先占用了 b。提交时 a 会成功，b 会失败。
    assert(cluster.allocate("other", 0, "b"));
    assert(plan.commit() == 0 && plan.closed());
    assert(cluster.nodes().at("a").available().gpu == 2);
    assert(cluster.jobs().at("other").tasks()[0].node_name() == "b");
    assert(session.snapshot.available_gpu() == 4 && cluster.available_gpu() == 2);
    for (const auto& task : cluster.jobs().at("train").tasks()) {
        assert(task.status() == TaskStatus::Pending && task.node_name().empty());
    }

    // 下一轮重新观察集群。移除竞争后，完整的 Gang 可以提交。
    Session next(cluster);
    assert(next.snapshot.available_gpu() == 2);
    assert(cluster.release("other", 0));
    Session stale(cluster);
    assert(cluster.allocate("other", 0, "b"));
    AllocateAction allocate;
    allocate.execute(stale);
    assert(stale.result.bound_tasks == 0 && stale.result.rolled_back_tasks == 3);
    assert(cluster.release("other", 0));
    Session retry(cluster);
    Statement fresh(retry);
    assert(fresh.allocate("train", 0, "a"));
    assert(fresh.allocate("train", 1, "b"));
    assert(fresh.commit() == 2 && cluster.available_gpu() == 0);
    std::cout << "提交冲突、整组撤销与重试测试通过\n";
}
