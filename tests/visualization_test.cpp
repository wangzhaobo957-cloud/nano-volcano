#include "controller/job_controller.h"
#include "scheduler/scheduler.h"
#include "visualizer/state_view.h"
#include <cassert>
#include <iostream>
#include <string>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {8, 16, 64}, "A100");
    JobController controller(cluster);
    assert(controller.submit({"train", 1, 1, {4, 8, 16}}));
    controller.sync();

    Scheduler scheduler(cluster);
    scheduler.run_round();
    controller.sync();
    scheduler.run_round();

    Session session(cluster);
    assert(session.start_task("train", 0));
    assert(session.finish_task("train", 0, TaskStatus::Succeeded));

    const std::string summary = visualizer::cluster_summary(cluster);
    assert(summary.find("Queues") != std::string::npos);
    assert(summary.find("default") != std::string::npos);
    assert(summary.find("allocated(gpu=0 cpu=0 memory=0)") != std::string::npos);
    assert(summary.find("node-a gpu_type=A100") != std::string::npos);
    assert(summary.find("available(gpu=8 cpu=16 memory=64)") != std::string::npos);
    assert(summary.find("train queue=default priority=0 status=Succeeded") != std::string::npos);
    assert(summary.find("train-worker-0 status=Succeeded node=-") != std::string::npos);

    const std::string timeline = visualizer::event_timeline(cluster.event_log());
    assert(timeline.find("RoundStarted") != std::string::npos);
    assert(timeline.find("JobSubmitted job=train queue=default") != std::string::npos);
    assert(timeline.find("TaskBound job=train task=train-worker-0 node=node-a") != std::string::npos);
    assert(timeline.find("TaskRunning job=train task=train-worker-0 node=node-a") != std::string::npos);
    assert(timeline.find("TaskSucceeded job=train task=train-worker-0 node=node-a") != std::string::npos);
    assert(timeline.find("ResourceReleased job=train task=train-worker-0 node=node-a") != std::string::npos);

    std::cout << "集群状态摘要和事件时间线可视化测试通过\n";
}
