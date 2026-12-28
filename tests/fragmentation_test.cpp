#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/actions/enqueue.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/binpack.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/spread.h"
#include <cassert>
#include <iostream>
#include <memory>

struct ExperimentResult {
    std::size_t bound = 0;
    int free_gpu = 0;
};

template <typename OrderPlugin>
ExperimentResult run_experiment(OrderPlugin& order) {
    Cluster cluster;
    cluster.add_node("a", {8});
    cluster.add_node("b", {8});
    cluster.add_node("c", {8});

    JobController controller(cluster);
    controller.submit({"job-1", 1, 1, {4}});
    controller.submit({"job-2", 1, 1, {4}});
    controller.submit({"job-3", 1, 1, {4}});
    controller.submit({"job-4", 1, 1, {6}});
    controller.sync();

    EnqueueAction enqueue;
    {
        Session session(cluster);
        enqueue.execute(session);
        assert(session.result.enqueued_jobs == 4);
    }
    controller.sync(); // InQueue PodGroup 现在生成 Task。

    GpuTypePredicatePlugin predicate;
    Session session(cluster, nullptr, &predicate, &order);
    AllocateAction allocate;
    allocate.execute(session);

    ExperimentResult result{session.result.bound_tasks, 0};
    for (const auto& [name, node] : cluster.nodes()) {
        result.free_gpu += node.available().gpu;
    }
    return result;
}

int main() {
    BinpackNodeOrderPlugin binpack;
    SpreadNodeOrderPlugin spread;
    const auto packed = run_experiment(binpack);
    const auto spread_out = run_experiment(spread);

    // Binpack 先把三个 4 卡任务压到节点上，最后的 6 卡任务仍可放入第三台节点。
    assert(packed.bound == 4);
    // Spread 把三个 4 卡任务分散到三台节点，每台只剩 4 卡，6 卡任务无法放置。
    assert(spread_out.bound == 3);
    // Binpack 多绑定了最后的 6 卡任务，因此总剩余 GPU 更少。
    assert(packed.free_gpu == 6);
    assert(spread_out.free_gpu == 12);

    std::cout << "Binpack 与 Spread GPU 碎片对比测试通过\n";
}
