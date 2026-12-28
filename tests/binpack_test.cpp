#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/binpack.h"
#include "scheduler/plugins/predicate.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("large", {8});
    cluster.add_node("small", {4});

    JobController controller(cluster);
    controller.submit({"train", 1, 1, {2}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    GpuTypePredicatePlugin predicate;
    BinpackNodeOrderPlugin binpack;
    Session session(cluster, nullptr, &predicate, &binpack);
    AllocateAction allocate;
    allocate.execute(session);

    // large 放置后剩余 6 卡，small 放置后剩余 2 卡，Binpack 应选择 small。
    assert(session.result.bound_tasks == 1);
    assert(cluster.jobs().at("train").tasks()[0].node_name() == "small");
    assert(cluster.nodes().at("small").available().gpu == 2);
    assert(cluster.nodes().at("large").available().gpu == 8);

    std::cout << "Binpack NodeOrder 选择最少剩余 GPU 节点测试通过\n";
}
