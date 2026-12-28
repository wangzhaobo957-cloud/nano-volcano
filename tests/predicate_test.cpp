#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/predicate.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("h100", {4}, "H100");
    cluster.add_node("a100", {4}, "A100");
    JobController controller(cluster);
    controller.submit({"train", 1, 1, {4}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    PredicatePlugin* predicate = nullptr;
    GpuTypePredicatePlugin gpu_type;
    Session session(cluster, nullptr, &gpu_type);
    AllocateAction allocate;
    allocate.execute(session);
    assert(session.result.bound_tasks == 1);
    assert(cluster.jobs().at("train").tasks()[0].node_name() == "a100");
    assert(predicate == nullptr);
    std::cout << "Predicate Plugin GPU 型号过滤测试通过\n";
}
