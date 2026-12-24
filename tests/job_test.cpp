#include "api/job.h"
#include "api/node.h"

#include <cassert>
#include <iostream>

int main() {
    Job job(JobSpec{
        .id = "train-01",
        .replicas = 4,
        .min_available = 3,
        .per_worker = Resource{.gpu = 2},
    });
    assert(job.tasks().empty());
    assert(job.activate_tasks());

    assert(job.spec().min_available == 3);
    assert(job.tasks().size() == 4);
    for (std::size_t i = 0; i < job.tasks().size(); ++i) {
        const Task& worker = job.tasks()[i];
        assert(worker.id() == "train-01-worker-" + std::to_string(i));
        assert(worker.job_id() == job.spec().id);
        assert(worker.request().gpu == 2);
        assert(worker.status() == TaskStatus::Pending);
        assert(worker.node_name().empty());
    }

    // 手动分配一个 Worker，观察 Job 内同一个 Task 的变化。
    Node node("node-a", Resource{.gpu = 8});
    bool ok = node.allocate(job.task(0));
    assert(ok && node.available().gpu == 6);
    assert(job.tasks()[0].status() == TaskStatus::Bound);
    assert(job.tasks()[0].node_name() == "node-a");
    assert(job.tasks()[1].status() == TaskStatus::Pending);
    ok = node.release(job.task(0));
    assert(ok && job.tasks()[0].status() == TaskStatus::Pending);
    assert(node.available().gpu == 8);

    auto expect_invalid = [](JobSpec spec) {
        try {
            Job invalid(spec);
            assert(false && "应拒绝无效的作业配置");
        } catch (const std::invalid_argument&) {
        }
    };
    expect_invalid({"", 4, 3, {2}});
    expect_invalid({"train", 0, 1, {2}});
    expect_invalid({"train", 4, 0, {2}});
    expect_invalid({"train", 4, 5, {2}});
    expect_invalid({"train", 4, 3, {-1}});

    std::cout << "Job 创建、分配、撤销和配置校验测试通过\n";
}
