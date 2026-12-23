#pragma once

#include "store/cluster.h"
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Statement 保存一轮调度中已经尝试的分配。
// allocate 会立即占用模拟集群资源，Discard 会按记录撤销它们。
class Statement {
public:
    explicit Statement(Cluster& cluster) : cluster_(cluster) {}

    bool allocate(const std::string& job_id, std::size_t task_index,
                  const std::string& node_name) {
        if (closed_ || !cluster_.allocate(job_id, task_index, node_name)) {
            return false;
        }
        operations_.push_back(Operation{job_id, task_index});
        return true;
    }

    // 满足 Gang 条件时保留所有已记录的分配。
    std::size_t commit() {
        if (closed_) {
            return 0;
        }
        closed_ = true;
        return operations_.size();
    }

    // 不满足 Gang 条件时撤销本 Statement 的全部分配。
    void discard() {
        if (closed_) {
            return;
        }
        for (auto it = operations_.rbegin(); it != operations_.rend(); ++it) {
            cluster_.release(it->job_id, it->task_index);
        }
        operations_.clear();
        closed_ = true;
    }

    bool closed() const { return closed_; }
    std::size_t size() const { return operations_.size(); }

private:
    struct Operation {
        std::string job_id;
        std::size_t task_index;
    };

    Cluster& cluster_;
    std::vector<Operation> operations_;
    bool closed_ = false;
};
