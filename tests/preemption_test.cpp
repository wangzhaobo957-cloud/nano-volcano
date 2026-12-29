#include "controller/job_controller.h"
#include "api/event.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/actions/enqueue.h"
#include "scheduler/actions/preempt.h"
#include "scheduler/actions/reclaim.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/node_order.h"
#include "scheduler/plugins/queue_order.h"
#include <cassert>
#include <iostream>
#include <algorithm>

int main() {
    Cluster cluster;
    cluster.add_node("node-a", {4});
    JobController controller(cluster);
    controller.submit({"low", 1, 1, {4}, "default", 0, true});
    controller.sync();

    EnqueueAction enqueue;
    AllocateAction allocate;
    {
        Session session(cluster);
        enqueue.execute(session);
    }
    controller.sync();
    {
        Session session(cluster);
        allocate.execute(session);
        assert(session.result.bound_tasks == 1);
    }

    controller.submit({"high", 1, 1, {4}, "default", 10, true});
    controller.sync();
    {
        Session session(cluster);
        enqueue.execute(session);
    }
    controller.sync();
    GpuTypePredicatePlugin predicate;
    FirstFitNodeOrderPlugin order;
    PreemptAction preempt;
    Session preempt_session(cluster, nullptr, &predicate, &order);
    preempt.execute(preempt_session);
    assert(preempt_session.result.preempted_tasks == 1);
    assert(cluster.jobs().at("low").tasks()[0].status() == TaskStatus::Pending);
    const auto low_events = cluster.event_log().events_for_task("low-worker-0");
    assert(std::any_of(low_events.begin(), low_events.end(), [](const Event& event) {
        return event.type == EventType::TaskPreempted;
    }));
    allocate.execute(preempt_session);
    assert(preempt_session.result.bound_tasks == 1);
    assert(cluster.jobs().at("high").tasks()[0].status() == TaskStatus::Bound);

    Cluster reclaim_cluster;
    reclaim_cluster.add_node("node-a", {4});
    assert(reclaim_cluster.create_queue({"protected", {2, 0, 0}, {}, 1}));
    assert(reclaim_cluster.create_queue({"borrower", {}, {}, 1}));
    JobController reclaim_controller(reclaim_cluster);
    reclaim_controller.submit({"borrowed", 1, 1, {4}, "borrower", 0, true});
    reclaim_controller.sync();
    Session reclaim_enqueue(reclaim_cluster);
    enqueue.execute(reclaim_enqueue);
    reclaim_controller.sync();
    Session borrowed_allocate(reclaim_cluster);
    allocate.execute(borrowed_allocate);
    assert(reclaim_cluster.jobs().at("borrowed").tasks()[0].status() == TaskStatus::Bound);

    reclaim_controller.submit({"protected-job", 1, 1, {2}, "protected", 1, true});
    reclaim_controller.sync();
    Session protected_enqueue(reclaim_cluster);
    enqueue.execute(protected_enqueue);
    reclaim_controller.sync();
    ReclaimAction reclaim;
    WeightedQueueOrderPlugin queue_order;
    Session reclaim_session(reclaim_cluster, nullptr, &predicate, &order, &queue_order);
    reclaim.execute(reclaim_session);
    assert(reclaim_session.result.reclaimed_tasks == 1);
    assert(reclaim_cluster.jobs().at("borrowed").tasks()[0].status() == TaskStatus::Pending);
    const auto borrowed_events = reclaim_cluster.event_log().events_for_task("borrowed-worker-0");
    assert(std::any_of(borrowed_events.begin(), borrowed_events.end(), [](const Event& event) {
        return event.type == EventType::TaskReclaimed;
    }));
    allocate.execute(reclaim_session);
    assert(reclaim_session.result.bound_tasks == 1);
    assert(reclaim_cluster.jobs().at("protected-job").tasks()[0].status() == TaskStatus::Bound);

    std::cout << "Priority Preempt 与 Queue Reclaim 测试通过\n";
}
