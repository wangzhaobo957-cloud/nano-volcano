#include "api/task.h"

#include <cassert>
#include <iostream>

int main() {
    const Task worker("train-01-worker-0", "train-01", Resource{.gpu = 4});

    assert(worker.id() == "train-01-worker-0");
    assert(worker.job_id() == "train-01");
    assert(worker.request().gpu == 4);
    assert(worker.status() == TaskStatus::Pending);
    assert(worker.node_name().empty());

    const Task cpu_only("train-01-reader", "train-01", Resource{.gpu = 0});
    assert(cpu_only.request().gpu == 0);

    auto expect_invalid = [](const std::string& id, const std::string& job_id, int gpu) {
        try {
            Task task(id, job_id, Resource{.gpu = gpu});
            assert(false && "无效任务应被拒绝");
        } catch (const std::invalid_argument&) {
            // 构造函数按预期拒绝了无效输入。
        }
    };
    expect_invalid("", "train-01", 4);
    expect_invalid("worker-0", "", 4);
    expect_invalid("worker-0", "train-01", -1);

    std::cout << "Task 测试通过\n";
}
