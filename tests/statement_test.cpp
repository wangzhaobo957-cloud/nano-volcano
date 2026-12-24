#include "scheduler/framework/statement.h"
#include "controller/job_controller.h"

#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", Resource{.gpu = 4});
    JobController controller(cluster);
    controller.submit({"train", 1, 1, {4}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    Statement discarded(cluster);
    assert(discarded.allocate("train", 0, "node-a"));
    assert(discarded.size() == 1);
    assert(cluster.nodes().at("node-a").available().gpu == 0);

    discarded.discard();
    assert(discarded.closed());
    assert(cluster.nodes().at("node-a").available().gpu == 4);
    assert(cluster.jobs().at("train").tasks()[0].status() == TaskStatus::Pending);

    Statement committed(cluster);
    assert(committed.allocate("train", 0, "node-a"));
    assert(committed.commit() == 1);
    assert(committed.closed());
    assert(cluster.nodes().at("node-a").available().gpu == 0);
    committed.discard();
    assert(cluster.nodes().at("node-a").available().gpu == 0);

    std::cout << "Statement 提交与撤销测试通过\n";
}
