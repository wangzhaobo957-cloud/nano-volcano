#pragma once

#include "kubernetes/resources.h"
#include <map>

namespace kubernetes {

// 模拟 Kubernetes API Server 的最小资源存储。
// 后续替换为真实客户端时，Adapter 的接口可以保持不变。
class InMemoryKubeApi { //内存kubernetes api
public:
    InMemoryKubeApi() {
        queues_.try_emplace("default", QueueResource{"default"});
    }

    bool create_queue(const QueueResource& resource) {
        if (resource.name.empty() || queues_.find(resource.name) != queues_.end()) return false;
        queues_.emplace(resource.name, resource);
        return true;
    }

    bool create_node(const NodeResource& resource) {
        if (resource.name.empty() || nodes_.find(resource.name) != nodes_.end()) return false;
        nodes_.emplace(resource.name, resource);//创建节点资源
        return true;
    }

    bool create_job(const JobResource& resource) {//创建作业资源
        if (resource.name.empty() || jobs_.find(resource.name) != jobs_.end()) return false;
        jobs_.emplace(resource.name, resource);//创建作业资源，名字和资源作为键值对
        return true;
    }

    bool upsert_pod_group(const PodGroupResource& resource) {
        if (resource.name.empty()) return false;
        pod_groups_[resource.name] = resource;
        return true;
    }

    bool upsert_pod(const PodResource& resource) {
        if (resource.name.empty()) return false;
        pods_[resource.name] = resource;
        return true;
    }

    bool update_pod_status(const std::string& name, PodPhase phase) {
        auto pod = pods_.find(name);
        if (pod == pods_.end()) return false;
        pod->second.phase = phase;
        return true;
    }

    const std::map<std::string, QueueResource>& queues() const { return queues_; }
    const std::map<std::string, NodeResource>& nodes() const { return nodes_; }
    const std::map<std::string, JobResource>& jobs() const { return jobs_; }
    const std::map<std::string, PodGroupResource>& pod_groups() const { return pod_groups_; }
    const std::map<std::string, PodResource>& pods() const { return pods_; }

    const PodResource* pod(const std::string& name) const {
        auto it = pods_.find(name);
        return it == pods_.end() ? nullptr : &it->second;
    }

private:
    std::map<std::string, QueueResource> queues_;//队列资源，name作为键，resource作为值
    std::map<std::string, NodeResource> nodes_;//节点资源，name作为键，resource作为值
    std::map<std::string, JobResource> jobs_;//作业资源，name作为键，resource作为值
    std::map<std::string, PodGroupResource> pod_groups_;//podgroup资源，name作为键，resource作为值
    std::map<std::string, PodResource> pods_;//pod资源，name作为键，resource作为值
};

} // namespace kubernetes
