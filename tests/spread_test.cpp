#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/spread.h"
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
    SpreadNodeOrderPlugin spread;
    Session session(cluster, nullptr, &predicate, &spread);
    AllocateAction allocate;
    allocate.execute(session);

    // large 放置后剩余 6 卡，small 放置后剩余 2 卡，Spread 应选择 large。
    assert(session.result.bound_tasks == 1);
    assert(cluster.jobs().at("train").tasks()[0].node_name() == "large");
    assert(cluster.nodes().at("large").available().gpu == 6);
    assert(cluster.nodes().at("small").available().gpu == 4);

    std::cout << "Spread NodeOrder 选择最多剩余 GPU 节点测试通过\n";
}
