#include "controller/job_controller.h"
#include "scheduler/scheduler.h"
#include "scheduler/framework/session.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {4});
    JobController controller(cluster);
    assert(controller.submit({"success-job", 1, 1, {4}}));
    controller.sync();

    Scheduler scheduler(cluster);
    scheduler.run_round();
    controller.sync();//第一次调谐为每一个Job创建podgroup
    const auto bound = scheduler.run_round();//一轮调度
    assert(bound.bound_tasks == 1);
    assert(cluster.jobs().at("success-job").tasks()[0].status() == TaskStatus::Bound);
    assert(cluster.jobs().at("success-job").status() == JobStatus::Running);
    assert(cluster.nodes().at("node-a").available().gpu == 0);
    assert(cluster.queues().at("default").allocated().gpu == 4);

    Session running_session(cluster);
    assert(!running_session.finish_task("success-job", 0, TaskStatus::Succeeded));
    assert(running_session.start_task("success-job", 0));
    assert(cluster.jobs().at("success-job").tasks()[0].status() == TaskStatus::Running);
    assert(cluster.nodes().at("node-a").available().gpu == 0);
    assert(running_session.finish_task("success-job", 0, TaskStatus::Succeeded));
    assert(cluster.jobs().at("success-job").tasks()[0].status() == TaskStatus::Succeeded);
    assert(cluster.jobs().at("success-job").status() == JobStatus::Succeeded);
    assert(cluster.jobs().at("success-job").tasks()[0].node_name().empty());
    assert(cluster.nodes().at("node-a").available().gpu == 4);
    assert(cluster.queues().at("default").allocated().gpu == 0);
    assert(!running_session.start_task("success-job", 0));
    assert(!running_session.finish_task("success-job", 0, TaskStatus::Failed));

    assert(controller.submit({"failed-job", 1, 1, {2}}));
    controller.sync();
    scheduler.run_round();
    controller.sync();
    scheduler.run_round();
    Session failed_session(cluster);
    assert(failed_session.start_task("failed-job", 0));
    assert(failed_session.finish_task("failed-job", 0, TaskStatus::Failed));
    assert(cluster.jobs().at("failed-job").status() == JobStatus::Failed);
    assert(cluster.nodes().at("node-a").available().gpu == 4);

    std::cout << "Task Bound、Running、Succeeded、Failed 和资源释放测试通过\n";
}
