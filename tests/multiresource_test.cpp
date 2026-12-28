#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/actions/enqueue.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/binpack.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/spread.h"
#include <cassert>
#include <iostream>
#include <string>

template <typename OrderPlugin>
std::string run_multi_resource_schedule(OrderPlugin& order) {
    Cluster cluster;
    cluster.add_node("a-balanced-gpu", {8, 16, 64});
    cluster.add_node("b-balanced-memory", {8, 32, 16});

    JobController controller(cluster);
    controller.submit({"train", 1, 1, {2, 8, 8}});
    controller.sync();

    EnqueueAction enqueue;
    {
        Session session(cluster);
        enqueue.execute(session);
        assert(session.result.enqueued_jobs == 1);
    }
    controller.sync();

    ResourcePredicatePlugin resources;
    Session session(cluster, nullptr, &resources, &order);
    AllocateAction allocate;
    allocate.execute(session);
    assert(session.result.bound_tasks == 1);
    return cluster.jobs().at("train").tasks()[0].node_name();
}

int main() {
    const Resource available{8, 16, 32};
    assert(available.fits(Resource{4, 8, 16}));
    assert(!available.fits(Resource{9, 1, 1}));
    assert(!available.fits(Resource{1, 17, 1}));
    assert(!available.fits(Resource{1, 1, 33}));
    assert(!available.fits(Resource{-1, 0, 0}));

    Cluster cluster;
    cluster.add_node("a-cpu-limited", {8, 2, 32});
    cluster.add_node("b-balanced", {8, 8, 32});
    Task task("worker", "train", {4, 4, 8});
    ResourcePredicatePlugin resources;
    assert(!resources.fits(task, cluster.nodes().at("a-cpu-limited")));
    assert(resources.fits(task, cluster.nodes().at("b-balanced")));

    Cluster cpu_insufficient;
    cpu_insufficient.add_node("gpu-rich", {8, 2, 32});
    JobController cpu_controller(cpu_insufficient);
    cpu_controller.submit({"cpu-job", 1, 1, {2, 4, 8}});
    cpu_controller.sync();
    EnqueueAction enqueue;
    Session cpu_session(cpu_insufficient);
    enqueue.execute(cpu_session);
    assert(cpu_session.result.enqueued_jobs == 0);
    assert(cpu_insufficient.pod_group("cpu-job")->phase() == PodGroupPhase::Pending);

    BinpackNodeOrderPlugin binpack;
    SpreadNodeOrderPlugin spread;
    assert(run_multi_resource_schedule(binpack) == "b-balanced-memory");
    assert(run_multi_resource_schedule(spread) == "a-balanced-gpu");

    std::cout << "多资源 Predicate、Enqueue 与 Binpack/Spread 测试通过\n";
}
