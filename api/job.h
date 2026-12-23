#pragma once

#include "task.h"
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

// 第一版只支持一种 Worker，所有副本申请相同数量的 GPU。
struct JobSpec {
    std::string id;//作业 ID
    int replicas;//副本数
    int min_available;//最低成员数
    Resource per_worker;//每个副本申请的资源
};

enum class JobPhase {
    Pending, // 已提交，但还没有获得调度准入
    InQueue  // 允许进入后续资源分配阶段
};

// Job 保存整组任务的需求和实例。创建 Task 时还不选择节点。
class Job {
public:
    explicit Job(const JobSpec& spec) : spec_(spec) {
        if (spec.id.empty() || spec.replicas <= 0 || spec.per_worker.gpu < 0) {
            throw std::invalid_argument("作业 ID 不能为空，副本数须为正，GPU 申请量不能为负");
        }
        if (spec.min_available < 1 || spec.min_available > spec.replicas) {
            throw std::invalid_argument("最低成员数应在 1 到副本数之间");
        }

        // replicas 决定创建多少个 Task。min_available 留给成组调度时判断。
        tasks_.reserve(spec.replicas);
        for (int i = 0; i < spec.replicas; ++i) {
            tasks_.emplace_back(spec.id + "-worker-" + std::to_string(i),
                                spec.id, spec.per_worker);
        }
    }

    const JobSpec& spec() const { return spec_; }
    const std::vector<Task>& tasks() const { return tasks_; }
    JobPhase phase() const { return phase_; }

    // 只由 Cluster 的 Enqueue 阶段调用。
    void mark_in_queue() { phase_ = JobPhase::InQueue; }

    // 将 Job 内的原任务交给 Node，绑定结果会保留在 Job 中。
    Task& task(std::size_t index) { return tasks_.at(index); }

private:
    JobSpec spec_;
    std::vector<Task> tasks_;//这里一个task就是一个所谓的worker
    JobPhase phase_ = JobPhase::Pending;//Job创建出来默认就是pending状态。
};
