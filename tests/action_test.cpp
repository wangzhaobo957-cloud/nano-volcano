#include "controller/job_controller.h"
#include "scheduler/scheduler.h"
#include <cassert>
#include <iostream>

// 在两个动作之间观察快照，验证顺序和共享的统计值。
class CheckAdmission final : public Action {
public:
    void execute(Session& session) const override {
        assert(session.snapshot.pod_group("train")->phase() == PodGroupPhase::InQueue);
        assert(session.result.enqueued_jobs == 1);
        assert(session.snapshot.jobs().at("train").tasks().empty());
    }
};

int main() {
    Cluster cluster;
    cluster.add_node("a", {4});
    JobController controller(cluster);
    controller.submit({"train", 2, 2, {2}});
    controller.sync();

    Scheduler scheduler(cluster);
    EnqueueAction enqueue;
    AllocateAction allocate;
    CheckAdmission check;
    auto first = scheduler.run_round({enqueue, check, allocate});
    assert(first.enqueued_jobs == 1 && first.bound_tasks == 0);

    // 轮中激活的任务要到下一份快照才能看到。
    Session old(cluster);
    controller.sync();
    allocate.execute(old);
    assert(old.result.bound_tasks == 0 && cluster.available_gpu() == 4);
    auto second = scheduler.run_round({allocate});
    assert(second.bound_tasks == 2 && cluster.available_gpu() == 0);

    // 重复申请失败不能撤销快照中原有的绑定。
    Session current(cluster);
    Statement retry(current);
    bool ok = retry.allocate("train", 0, "a");
    assert(!ok && current.snapshot.available_gpu() == 0);
    std::cout << "Action 顺序、共享上下文与快照测试通过\n";
}
