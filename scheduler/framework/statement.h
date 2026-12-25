#pragma once

#include "scheduler/framework/session.h"
#include <cstddef>
#include <string>
#include <vector>

// 一个 Statement 拥有一组快照预留。Session 必须比它活得更久。
class Statement {
public:
    explicit Statement(Session& session) : session_(session) {}
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    ~Statement() { discard(); } // 提前退出且未提交时也归还预留

    // 试排只改快照。记录目标节点，提交时要在同一节点重新校验。
    bool allocate(const std::string& job_id, std::size_t task_index,
                  const std::string& node_name) {
        if (closed_) return false;
        operations_.push_back({job_id, task_index, node_name});
        try {
            if (session_.snapshot.allocate(job_id, task_index, node_name)) {
                return true;
            }
        } catch (...) {
            operations_.pop_back();
            throw;
        }
        operations_.pop_back();
        return false;
    }

    // 单线程模型中逐个写入。任一绑定失败，撤销本次已写入的部分。
    std::size_t commit() {
        if (closed_) return 0;
        std::size_t applied = 0;
        try {
            for (const auto& op : operations_) {
                if (!session_.cluster.allocate(op.job_id, op.task_index, op.node_name)) {
                    break;
                }
                ++applied;
            }
        } catch (...) {
            rollback_commit(applied);
            throw;
        }
        if (applied != operations_.size()) {
            rollback_commit(applied);
            return 0;
        }
        closed_ = true;
        return applied;
    }

    // Gang 门槛未满足时，真实集群尚未写入，只需撤销快照预留。
    void discard() {
        if (closed_) return;
        for (auto it = operations_.rbegin(); it != operations_.rend(); ++it) {
            session_.snapshot.release(it->job_id, it->task_index);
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
        std::string node_name;
    };

    void rollback_commit(std::size_t applied) {
        // 失败的那一项可能已被别人绑定，不能释放它。
        while (applied > 0) {
            const auto& op = operations_[--applied];
            session_.cluster.release(op.job_id, op.task_index);
        }
        discard();
    }

    Session& session_;
    std::vector<Operation> operations_;
    bool closed_ = false;
};
