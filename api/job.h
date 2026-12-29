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
    std::string queue = "default";//所属队列，job会绑定queue
    int priority = 0;//数值越大，作业优先级越高
    bool preemptible = true;//该作业的已绑定 Task 是否可以成为抢占受害者
};

enum class JobStatus {
    Pending,
    Running,
    Succeeded,
    Failed
};

// Job 保存整组任务的需求和实例。创建 Task 时还不选择节点。
class Job {
public:
    explicit Job(const JobSpec& spec) : spec_(spec) {
        if (spec.id.empty() || spec.queue.empty() || spec.replicas <= 0 ||
            spec.priority < 0 || !spec.per_worker.non_negative()) {
            throw std::invalid_argument("作业 ID 和 Queue 不能为空，副本数须为正，资源申请量不能为负");
        }
        if (spec.min_available < 1 || spec.min_available > spec.replicas) {
            throw std::invalid_argument("最低成员数应在 1 到副本数之间");
        }

    }

    const JobSpec& spec() const { return spec_; }
    const std::vector<Task>& tasks() const { return tasks_; }

    JobStatus status() const {
        if (tasks_.empty()) return JobStatus::Pending;
        bool all_succeeded = true;
        bool has_active = false;
        for (const Task& task : tasks_) {
            if (task.status() == TaskStatus::Failed) return JobStatus::Failed;
            if (task.status() != TaskStatus::Succeeded) all_succeeded = false;
            if (task.status() == TaskStatus::Bound || task.status() == TaskStatus::Running) {
                has_active = true;
            }
        }
        if (all_succeeded) return JobStatus::Succeeded;
        if (has_active) return JobStatus::Running;
        return JobStatus::Pending;
    }

    bool activate_tasks() {//激活任务就是创建任务，放到job里
        if (!tasks_.empty()) return false;//如果任务已经激活了，就返回false
        tasks_.reserve(spec_.replicas);
        for (int i = 0; i < spec_.replicas; ++i) {
            tasks_.emplace_back(spec_.id + "-worker-" + std::to_string(i),
                                spec_.id, spec_.per_worker);
        }
        return true;
    }
    // 将 Job 内的原任务交给 Node，绑定结果会保留在 Job 中。
    Task& task(std::size_t index) { return tasks_.at(index); }

private:
    JobSpec spec_;
    std::vector<Task> tasks_;//这里一个task就是一个所谓的worker
};
