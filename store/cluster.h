#pragma once

#include "api/job.h"
#include "api/node.h"
#include "api/pod_group.h"
#include "api/queue.h"
#include "store/event_log.h"
#include <cstddef>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>

// 集群统一保存节点和作业。调用者指定目标节点，Cluster 负责找到对应的对象。
class Cluster {
public:
    Cluster() {
        queues_.try_emplace("default", QueueSpec{"default"});
    }

    bool create_queue(const QueueSpec& spec) {//创建队列
        if (spec.id.empty() || queues_.find(spec.id) != queues_.end()) return false;
        queues_.try_emplace(spec.id, spec);//插入一个队列
        return true;
    }

    // 同名节点或同 ID 作业已存在时，保留原对象及其分配记录。
    bool add_node(const std::string& name, Resource capacity,
                  const std::string& gpu_type = "generic",
                  std::unordered_map<std::string, std::string> labels = {}) {
        return nodes_.try_emplace(name, name, capacity, gpu_type, std::move(labels)).second;
    }

    bool submit_job(const JobSpec& spec) {
        if (jobs_.find(spec.id) != jobs_.end() || queues_.find(spec.queue) == queues_.end()) {
            return false;//作业已存在返回false
        }
        jobs_.emplace(spec.id, spec);//添加作业
        record_event({.type = EventType::JobSubmitted,
                      .job_id = spec.id,
                      .queue_id = spec.queue});
        return true;//返回true
    }

    // 由 JobController 在调谐时调用，而不是由提交 Job 直接隐式创建。
    bool create_pod_group(const std::string& job_id) {//创建PodGroup
        auto job = jobs_.find(job_id);
        if (job == jobs_.end() || pod_groups_.find(job_id) != pod_groups_.end()) {
            return false;//作业不存在或PodGroup已存在返回false
        }
        pod_groups_.try_emplace(job_id, job_id, job->second.spec().min_available);//创建PodGroup
        record_event({.type = EventType::PodGroupCreated,
                      .job_id = job_id,
                      .queue_id = job->second.spec().queue});
        return true;//返回true
    }

    // 外部可以观察集群，分配和撤销统一通过下面的接口完成。
    const std::map<std::string, Node>& nodes() const { return nodes_; }
    const std::map<std::string, Job>& jobs() const { return jobs_; }
    const std::map<std::string, PodGroup>& pod_groups() const { return pod_groups_; }
    const std::map<std::string, Queue>& queues() const { return queues_; }
    const EventLog& event_log() const { return event_log_; }

    void set_event_round(std::size_t round) { current_round_ = round; }

    void record_event(Event event) {//记录事件
        if (event.round == 0) event.round = current_round_;
        event_log_.append(std::move(event));
    }

    const Queue* queue(const std::string& id) const {
        auto it = queues_.find(id);
        return it == queues_.end() ? nullptr : &it->second;
    }

    const PodGroup* pod_group(const std::string& job_id) const {//返回作业对应的PodGroup
        auto group = pod_groups_.find(job_id);
        return group == pod_groups_.end() ? nullptr : &group->second;
    }
    // 激活作业的任务
    bool activate_job_tasks(const std::string& job_id) {
        auto job = jobs_.find(job_id);//查找作业
        if (job == jobs_.end() || !job->second.activate_tasks()) return false;//如果作业不存在或任务激活失败，返回false
        for (const Task& task : job->second.tasks()) {//遍历作业的所有任务
            record_event({.type = EventType::TaskActivated,
                          .job_id = job_id,
                          .task_id = task.id(),
                          .queue_id = job->second.spec().queue});
        }
        return true;
    }

    int available_gpu() const {//返回集群中所有节点的可用gpu数量
        return available_resource().gpu;
    }

    Resource available_resource() const {
        Resource total;
        for (const auto& [name, node] : nodes_) {
            const Resource available = node.available();
            total.gpu += available.gpu;
            total.cpu += available.cpu;
            total.memory += available.memory;
        }
        return total;
    }

    Resource capacity_resource() const {
        Resource total;
        for (const auto& [name, node] : nodes_) {
            const Resource& capacity = node.capacity();
            total.gpu += capacity.gpu;
            total.cpu += capacity.cpu;
            total.memory += capacity.memory;
        }
        return total;
    }

    bool enqueue(const std::string& job_id) {//入队作业
        auto job = jobs_.find(job_id);
        auto group = pod_groups_.find(job_id);
        if (job == jobs_.end() || group == pod_groups_.end() ||
            group->second.phase() != PodGroupPhase::Pending) {
            return false;
        }
        group->second.mark_in_queue();//将PodGroup标记为入队
        record_event({.type = EventType::JobEnqueued,
                      .job_id = job_id,
                      .queue_id = job->second.spec().queue});
        return true;
    }

    bool allocate(const std::string& job_id, std::size_t index,
                  const std::string& node_name) {//分配任务
        auto job = jobs_.find(job_id);
        Task* task = find_task(job_id, index);
        auto node = nodes_.find(node_name);
        auto queue = job == jobs_.end() ? queues_.end() : queues_.find(job->second.spec().queue);
        if (!task || node == nodes_.end() || queue == queues_.end() ||
            !queue->second.can_allocate(task->request())) {
            return false;
        }
        if (!node->second.allocate(*task)) return false;
        if (queue->second.allocate(task->request())) {
            record_event({.type = EventType::TaskBound,
                          .job_id = job_id,
                          .task_id = task->id(),
                          .node_name = node_name,
                          .queue_id = job->second.spec().queue});
            return true;
        }
        node->second.release(*task);
        return false;
    }

    // Task 已记录它在哪台机器上，撤销时无需再次指定节点。
    bool release(const std::string& job_id, std::size_t index,
                 EventType event_type = EventType::TaskReleased,
                 std::string reason = {}) {//撤销任务
        Task* task = find_task(job_id, index);//
        if (!task || task->status() != TaskStatus::Bound) {
            return false;
        }
        auto job = jobs_.find(job_id);
        const std::string task_id = task->id();
        const std::string node_name = task->node_name();
        auto queue = job == jobs_.end() ? queues_.end() : queues_.find(job->second.spec().queue);
        if (queue == queues_.end() || !queue->second.can_release(task->request())) return false;
        if (!nodes_.at(task->node_name()).release(*task)) return false;
        if (!queue->second.release(task->request())) return false;
        record_event({.type = event_type,
                      .job_id = job_id,
                      .task_id = task_id,
                      .node_name = node_name,
                      .queue_id = job->second.spec().queue,
                      .reason = std::move(reason)});
        return true;
    }

    bool start_task(const std::string& job_id, std::size_t index) {
        Task* task = find_task(job_id, index);
        if (!task || task->node_name().empty()) return false;
        auto node = nodes_.find(task->node_name());
        if (node == nodes_.end() || !node->second.start(*task)) return false;
        record_event({.type = EventType::TaskRunning,
                      .job_id = job_id,
                      .task_id = task->id(),
                      .node_name = task->node_name(),
                      .queue_id = jobs_.at(job_id).spec().queue});
        return true;
    }

    bool finish_task(const std::string& job_id, std::size_t index,
                     TaskStatus terminal_status) {
        Task* task = find_task(job_id, index);
        if (!task || task->node_name().empty()) return false;
        auto job = jobs_.find(job_id);
        auto node = nodes_.find(task->node_name());
        const std::string task_id = task->id();
        const std::string node_name = task->node_name();
        auto queue = job == jobs_.end() ? queues_.end() : queues_.find(job->second.spec().queue);
        if (node == nodes_.end() || queue == queues_.end() ||
            !queue->second.can_release(task->request())) return false;
        if (!node->second.finish(*task, terminal_status)) return false;
        if (!queue->second.release(task->request())) return false;
        record_event({.type = terminal_status == TaskStatus::Succeeded
                                  ? EventType::TaskSucceeded
                                  : EventType::TaskFailed,
                      .job_id = job_id,
                      .task_id = task_id,
                      .node_name = node_name,
                      .queue_id = job->second.spec().queue});
        record_event({.type = EventType::ResourceReleased,
                      .job_id = job_id,
                      .task_id = task_id,
                      .node_name = node_name,
                      .queue_id = job->second.spec().queue,
                      .reason = "task finished"});
        return true;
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
    std::map<std::string, PodGroup> pod_groups_;//podgroup，集群中有哪些podgroup
    std::map<std::string, Queue> queues_;//共享资源的队列
    EventLog event_log_;//事件日志
    std::size_t current_round_ = 0;//当前调度轮次
};
//解释，集群上面有节点和作业，一个作业可以有很多Task
