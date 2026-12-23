#pragma once

#include "api/job.h"
#include "api/node.h"
#include <cstddef>
#include <map>
#include <string>

// 集群统一保存节点和作业。调用者指定目标节点，Cluster 负责找到对应的对象。
class Cluster {
public:
    // 同名节点或同 ID 作业已存在时，保留原对象及其分配记录。
    bool add_node(const std::string& name, Resource capacity) {
        return nodes_.try_emplace(name, name, capacity).second;
    }

    bool submit_job(const JobSpec& spec) {
        return jobs_.try_emplace(spec.id, spec).second;
    }

    // 外部可以观察集群，分配和撤销统一通过下面的接口完成。
    const std::map<std::string, Node>& nodes() const { return nodes_; }
    const std::map<std::string, Job>& jobs() const { return jobs_; }

    bool allocate(const std::string& job_id, std::size_t index,
                  const std::string& node_name) {//分配任务
        Task* task = find_task(job_id, index);
        auto node = nodes_.find(node_name);
        if (!task || node == nodes_.end()) {
            return false;
        }
        return node->second.allocate(*task);
    }

    // Task 已记录它在哪台机器上，撤销时无需再次指定节点。
    bool release(const std::string& job_id, std::size_t index) {//撤销任务
        Task* task = find_task(job_id, index);//
        if (!task || task->status() != TaskStatus::Bound) {
            return false;
        }
        return nodes_.at(task->node_name()).release(*task);
    }

private:
    // 返回 Job 中原有的 Task，避免在副本上更新绑定状态。
    Task* find_task(const std::string& job_id, std::size_t index) {
        auto job = jobs_.find(job_id);
        if (job == jobs_.end() || index >= job->second.tasks().size()) {
            return nullptr;
        }
        return &job->second.task(index);
    }

    std::map<std::string, Node> nodes_;//节点。集群中有哪些节点
    // 作业 ID 到作业的映射，避免在副本上更新绑定状态。
    std::map<std::string, Job> jobs_;//作业，集群中有哪些作业
};
//解释，集群上面有节点和作业，一个作业可以有很多Task
