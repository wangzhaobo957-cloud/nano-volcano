#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/and_predicate.h"
#include "scheduler/plugins/label_predicate.h"
#include "scheduler/plugins/node_order.h"
#include "scheduler/plugins/predicate.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("general", {8}, "H100", {{"pool", "general"}});
    cluster.add_node("training", {8}, "H100", {{"pool", "training"}});

    JobController controller(cluster);
    controller.submit({"train", 1, 1, {2}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    NodeLabelPredicatePlugin training_pool("pool", "training");
    GpuTypePredicatePlugin gpu_type;
    AndPredicatePlugin combined({&gpu_type, &training_pool});
    FirstFitNodeOrderPlugin order;
    Session session(cluster, nullptr, &combined, &order);
    AllocateAction allocate;
    allocate.execute(session);

    assert(session.result.bound_tasks == 1);
    assert(cluster.jobs().at("train").tasks()[0].node_name() == "training");
    std::cout << "Node Label Predicate 标签过滤测试通过\n";
}
