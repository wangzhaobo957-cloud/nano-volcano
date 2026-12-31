#pragma once

#include "resource.h"
#include <stdexcept>
#include <string>
#include <utility>

enum class TaskStatus {
    Pending,   // 等待调度
    Bound,     // 已分配节点
    Running,   // 正在运行
    Succeeded, // 执行成功
    Failed     // 执行失败
};

// 一个 Task 表示一个需要独立选择节点的 Worker，对应 Volcano 中的 TaskInfo。
class Task {
public:
    Task(const std::string& id, const std::string& job_id, Resource request,
         std::string gpu_type = "generic")
        : id_(id), job_id_(job_id), request_(request), gpu_type_(std::move(gpu_type)) {
        if (id.empty() || job_id.empty()) {
            throw std::invalid_argument("任务 ID 和作业 ID 不能为空");
        }
        if (!request.non_negative()) {
            throw std::invalid_argument("申请的资源数量不能为负数");
        }
        if (gpu_type_.empty()) throw std::invalid_argument("GPU 型号不能为空");
    }

    const std::string& id() const { return id_; }
    const std::string& job_id() const { return job_id_; }
    Resource request() const { return request_; }
    const std::string& gpu_type() const { return gpu_type_; }
    const std::string& node_name() const { return node_name_; }
    TaskStatus status() const { return status_; }

private:
    // 由 Node 在更新分配记录时同步改变绑定状态。
    friend class Node;

    // 创建时就知道任务属于哪个作业、需要多少资源。
    std::string id_;//任务 ID
    std::string job_id_;//作业 ID
    Resource request_;//申请的资源
    std::string gpu_type_;//x

    // 新任务尚未分配节点，也没有占用 GPU。
    std::string node_name_;//节点名称
    TaskStatus status_ = TaskStatus::Pending;//任务状态
};
