#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/node_order.h"
#include "scheduler/plugins/predicate.h"
#include <cassert>
#include <iostream>
class PreferNamedNode final : public NodeOrderPlugin { public: int score(const Task&, const Node& n) const override { return n.gpu_type() == "preferred" ? 100 : 0; } };
int main() {
    Cluster cluster; cluster.add_node("a", {4}, "ordinary"); cluster.add_node("b", {4}, "preferred");
    JobController c(cluster); c.submit({"train", 1, 1, {4}}); c.sync(); cluster.enqueue("train"); c.sync();
    GpuTypePredicatePlugin predicate; PreferNamedNode order; Session session(cluster, nullptr, &predicate, &order);
    AllocateAction allocate; allocate.execute(session);
    assert(session.result.bound_tasks == 1); assert(cluster.jobs().at("train").tasks()[0].node_name() == "b");
    std::cout << "NodeOrder Plugin 评分选择测试通过\n";
}
