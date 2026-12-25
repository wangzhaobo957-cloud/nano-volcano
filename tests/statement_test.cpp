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

    Session discarded_session(cluster);
    Statement discarded(discarded_session);
    assert(discarded.allocate("train", 0, "node-a"));
    assert(discarded.size() == 1);
    assert(discarded_session.snapshot.available_gpu() == 0);
    assert(cluster.available_gpu() == 4);

    discarded.discard();
    assert(discarded.closed());
    assert(discarded_session.snapshot.available_gpu() == 4);
    {
        Statement abandoned(discarded_session);
        assert(abandoned.allocate("train", 0, "node-a"));
    }
    assert(discarded_session.snapshot.available_gpu() == 4);
    assert(cluster.nodes().at("node-a").available().gpu == 4);
    assert(cluster.jobs().at("train").tasks()[0].status() == TaskStatus::Pending);

    Session committed_session(cluster);
    Statement committed(committed_session);
    assert(committed.allocate("train", 0, "node-a"));
    assert(committed.commit() == 1);
    assert(committed.closed());
    assert(committed.commit() == 0);
    assert(!committed.allocate("train", 0, "node-a"));
    assert(cluster.nodes().at("node-a").available().gpu == 0);
    committed.discard();
    assert(cluster.nodes().at("node-a").available().gpu == 0);

    std::cout << "Statement 提交与撤销测试通过\n";
}
