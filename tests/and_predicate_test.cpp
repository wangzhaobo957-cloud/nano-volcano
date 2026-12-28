#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/and_predicate.h"
#include "scheduler/plugins/node_order.h"
#include "scheduler/plugins/predicate.h"
#include <cassert>
#include <iostream>

class AtLeastFourGpuPredicate final : public PredicatePlugin {
public:
    bool fits(const Task&, const Node& node) const override {
        return node.available().gpu >= 4;
    }
};

class H100Predicate final : public PredicatePlugin {
public:
    bool fits(const Task&, const Node& node) const override {
        return node.gpu_type() == "H100";
    }
};

int main() {
    Cluster cluster;
    cluster.add_node("small-h100", {2}, "H100");
    cluster.add_node("large-a100", {8}, "A100");
    cluster.add_node("large-h100", {8}, "H100");

    JobController controller(cluster);
    controller.submit({"train", 1, 1, {2}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    H100Predicate gpu_type;
    AtLeastFourGpuPredicate capacity;
    AndPredicatePlugin combined({&gpu_type, &capacity});
    FirstFitNodeOrderPlugin order;
    Session session(cluster, nullptr, &combined, &order);
    AllocateAction allocate;
    allocate.execute(session);

    // small-h100 型号正确但容量规则失败，large-a100 容量足够但型号错误。
    assert(session.result.bound_tasks == 1);
    assert(cluster.jobs().at("train").tasks()[0].node_name() == "large-h100");

    std::cout << "AndPredicate 多规则组合过滤测试通过\n";
}
