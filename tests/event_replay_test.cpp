#include "controller/job_controller.h"
#include "scheduler/framework/session.h"
#include "scheduler/scheduler.h"
#include <algorithm>
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {4});
    JobController controller(cluster);
    assert(controller.submit({"train", 1, 1, {4}}));
    controller.sync();

    Scheduler scheduler(cluster);
    scheduler.run_round();
    controller.sync();
    scheduler.run_round();

    Session session(cluster);
    assert(session.start_task("train", 0));
    assert(session.finish_task("train", 0, TaskStatus::Succeeded));

    const auto task_events = cluster.event_log().events_for_task("train-worker-0");
    assert(task_events.size() == 5);
    assert(task_events[0].type == EventType::TaskActivated);
    assert(task_events[1].type == EventType::TaskBound);
    assert(task_events[2].type == EventType::TaskRunning);
    assert(task_events[3].type == EventType::TaskSucceeded);
    assert(task_events[4].type == EventType::ResourceReleased);
    assert(task_events[1].node_name == "node-a");
    for (std::size_t index = 1; index < task_events.size(); ++index) {
        assert(task_events[index - 1].sequence < task_events[index].sequence);
    }

    const auto job_events = cluster.event_log().events_for_job("train");
    assert(std::any_of(job_events.begin(), job_events.end(), [](const Event& event) {
        return event.type == EventType::JobSubmitted;
    }));
    assert(std::any_of(job_events.begin(), job_events.end(), [](const Event& event) {
        return event.type == EventType::PodGroupCreated;
    }));
    assert(std::any_of(job_events.begin(), job_events.end(), [](const Event& event) {
        return event.type == EventType::JobEnqueued;
    }));

    std::size_t rounds_started = 0;
    std::size_t rounds_finished = 0;
    for (const Event& event : cluster.event_log().events()) {
        if (event.type == EventType::RoundStarted) ++rounds_started;
        if (event.type == EventType::RoundFinished) ++rounds_finished;
    }
    assert(rounds_started == 2 && rounds_finished == 2);

    std::cout << "事件日志与 Task 生命周期回放测试通过\n";
}
