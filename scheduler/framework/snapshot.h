#pragma once

#include "store/cluster.h"

class ClusterSnapshot {
public:
    explicit ClusterSnapshot(const Cluster& source)
        : nodes_(source.nodes()), jobs_(source.jobs()), pod_groups_(source.pod_groups()), queues_(source.queues()) {}

    const std::map<std::string, Node>& nodes() const { return nodes_; }
    const std::map<std::string, Job>& jobs() const { return jobs_; }
    const std::map<std::string, Queue>& queues() const { return queues_; }
    const Queue* queue(const std::string& id) const {
        auto it = queues_.find(id);
        return it == queues_.end() ? nullptr : &it->second;
    }
    const PodGroup* pod_group(const std::string& id) const {
        auto it = pod_groups_.find(id);
        return it == pod_groups_.end() ? nullptr : &it->second;
    }
    void mark_in_queue(const std::string& id) {
        pod_groups_.at(id).mark_in_queue();
    }

    int available_gpu() const {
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
    bool allocate(const std::string& job_id, std::size_t index, const std::string& node_name) {
        auto job = jobs_.find(job_id);
        auto node = nodes_.find(node_name);
        auto queue = job == jobs_.end() ? queues_.end() : queues_.find(job->second.spec().queue);
        if (job == jobs_.end() || node == nodes_.end() || queue == queues_.end() ||
            index >= job->second.tasks().size()) return false;
        Task& task = job->second.task(index);
        if (!queue->second.can_allocate(task.request()) || !node->second.allocate(task)) return false;
        if (queue->second.allocate(task.request())) return true;
        node->second.release(task);
        return false;
    }
    bool release(const std::string& job_id, std::size_t index) {
        auto job = jobs_.find(job_id);
        if (job == jobs_.end() || index >= job->second.tasks().size()) return false;
        Task& task = job->second.task(index);
        auto node = nodes_.find(task.node_name());
        auto queue = queues_.find(job->second.spec().queue);
        if (node == nodes_.end() || queue == queues_.end() || !queue->second.can_release(task.request())) return false;
        if (!node->second.release(task)) return false;
        return queue->second.release(task.request());
    }

    bool start_task(const std::string& job_id, std::size_t index) {
        auto job = jobs_.find(job_id);
        if (job == jobs_.end() || index >= job->second.tasks().size()) return false;
        Task& task = job->second.task(index);
        auto node = nodes_.find(task.node_name());
        return node != nodes_.end() && node->second.start(task);
    }

    bool finish_task(const std::string& job_id, std::size_t index,
                     TaskStatus terminal_status) {
        auto job = jobs_.find(job_id);
        if (job == jobs_.end() || index >= job->second.tasks().size()) return false;
        Task& task = job->second.task(index);
        auto node = nodes_.find(task.node_name());
        auto queue = queues_.find(job->second.spec().queue);
        if (node == nodes_.end() || queue == queues_.end() ||
            !queue->second.can_release(task.request())) return false;
        if (!node->second.finish(task, terminal_status)) return false;
        return queue->second.release(task.request());
    }
private:
    std::map<std::string, Node> nodes_;
    std::map<std::string, Job> jobs_;
    std::map<std::string, PodGroup> pod_groups_;
    std::map<std::string, Queue> queues_;
};
