#pragma once

#include "task.h"
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

// 一台模拟计算节点。按任务 ID 保存分配记录，余量按需计算。
class Node {
public:
    Node(const std::string& name, Resource capacity, std::string gpu_type = "generic",
         std::unordered_map<std::string, std::string> labels = {})
        : name_(name), gpu_type_(std::move(gpu_type)), capacity_(capacity), labels_(std::move(labels)) {
        if (name.empty()) {
            throw std::invalid_argument("节点名称不能为空");
        }
        if (!capacity.non_negative()) {
            throw std::invalid_argument("节点资源容量不能为负数");
        }
        if (gpu_type_.empty()) throw std::invalid_argument("GPU 型号不能为空");
    }

    const std::string& gpu_type() const { return gpu_type_; }
    const Resource& capacity() const { return capacity_; }

    bool has_label(const std::string& key, const std::string& value) const {
        const auto label = labels_.find(key);
        return label != labels_.end() && label->second == value;
    }

    Resource available() const {//可用资源
        Resource free = capacity_;
        for (const auto& [task_id, allocated] : allocations_) {
            free.gpu -= allocated.gpu;
            free.cpu -= allocated.cpu;
            free.memory -= allocated.memory;
        }
        return free;
    }

    // 同一次分配同时更新节点的资源记录和任务的归属。
    bool allocate(Task& task) {
        if (task.status() != TaskStatus::Pending || !available().fits(task.request())) {
            return false;//只有pending的任务才能分配，且可用资源必须足够申请量
        }

        // 先准备名称，插入成功后用不会抛出异常的 swap 完成绑定。
        std::string node_name = name_;
        if (!allocations_.emplace(task.id(), task.request()).second) {
            return false;
        }
        task.node_name_.swap(node_name);
        task.status_ = TaskStatus::Bound;
        return true;
    }

    // 撤销尚未启动的任务，让它可以重新选择节点。
    bool release(Task& task) {
        if (task.status() != TaskStatus::Bound || task.node_name() != name_) {
            return false;//只有已绑定的任务才能撤销
               }
        if (allocations_.erase(task.id()) == 0) {
            return false;//任务不存在
        }
        task.node_name_.clear();
        task.status_ = TaskStatus::Pending;
        return true;
    }

    bool start(Task& task) {
        if (task.status() != TaskStatus::Bound || task.node_name() != name_ ||
            allocations_.find(task.id()) == allocations_.end()) {
            return false;
        }
        task.status_ = TaskStatus::Running;
        return true;
    }

    bool finish(Task& task, TaskStatus terminal_status) {
        if ((terminal_status != TaskStatus::Succeeded &&
             terminal_status != TaskStatus::Failed) ||
            task.status() != TaskStatus::Running || task.node_name() != name_) {
            return false;
        }
        if (allocations_.erase(task.id()) == 0) return false;
        task.node_name_.clear();
        task.status_ = terminal_status;
        return true;
    }

private:
    std::string name_;//名称
    std::string gpu_type_;//GPU型号
    Resource capacity_; // 容量
    std::unordered_map<std::string, std::string> labels_;//节点标签
    std::unordered_map<std::string, Resource> allocations_;//已分配资源
};
