#include "controller/job_controller.h"
#include "scheduler/framework/session.h"
#include "scheduler/framework/statement.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {4});
    JobController controller(cluster);
    controller.submit({"train", 1, 1, {2}});
    controller.sync();
    cluster.enqueue("train");
    controller.sync();

    Session session(cluster);
    assert(session.snapshot.available_gpu() == 4);
    cluster.add_node("node-b", {8});
    assert(cluster.available_gpu() == 12);
    assert(session.snapshot.available_gpu() == 4);

    Statement statement(session);
    assert(statement.allocate("train", 0, "node-a"));
    assert(session.snapshot.available_gpu() == 2);
    assert(cluster.nodes().at("node-a").available().gpu == 2);
    statement.commit();
    std::cout << "Cluster Snapshot 隔离与同步分配测试通过\n";
}
