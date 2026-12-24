#pragma once

#include "scheduler/framework/session.h"
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Statement 保存一轮调度中已经尝试的分配。
// allocate 会立即占用模拟集群资源，Discard 会按记录撤销它们。
class Statement {
public:
    explicit Statement(Session& session) : session_(session) {}

    bool allocate(const std::string& job_id, std::size_t task_index,
                  const std::string& node_name) {//申请资源能否成功
        if (closed_ || !session_.snapshot.allocate(job_id, task_index, node_name)) {
            return false;
        }
        // 只有本次成功预留了快照资源，才可以在写入失败时撤销它。
        if (!session_.cluster.allocate(job_id, task_index, node_name)) {
            session_.snapshot.release(job_id, task_index);
            return false;//向集群申请资源
        }
        operations_.push_back(Operation{job_id, task_index});//记录操作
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
            session_.cluster.release(it->job_id, it->task_index);
            session_.snapshot.release(it->job_id, it->task_index);
        }
        operations_.clear();
        closed_ = true;
    }

    bool closed() const { return closed_; }//是否关闭
    std::size_t size() const { return operations_.size(); }//操作记录大小

private:
    struct Operation {//操作记录
        std::string job_id;//作业 ID
        std::size_t task_index;//任务索引
    };

    Session& session_;//本轮调度上下文
    std::vector<Operation> operations_;//操作记录
    bool closed_ = false;//是否关闭
};
