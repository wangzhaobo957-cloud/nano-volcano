#pragma once

#include "scheduler/framework/snapshot.h"
#include "scheduler/plugins/job_ready.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/node_order.h"
#include <cstddef>

// 一轮结束时只带走统计值，不保留指向集群对象的引用。
struct RoundResult {
    std::size_t enqueued_jobs = 0;//入队作业数量
    std::size_t bound_tasks = 0;//绑定任务数量
    std::size_t rolled_back_tasks = 0;//回滚任务数量
};

// 每轮创建一次，所有阶段共享。调度决策读取本轮快照。
struct Session {//会话对象
    explicit Session(Cluster& source, const JobReadyPlugin* ready_plugin = nullptr, const PredicatePlugin* predicate = nullptr, const NodeOrderPlugin* node_order = nullptr)
        : cluster(source), snapshot(source), ready_plugin_(ready_plugin), predicate_(predicate), node_order_(node_order) {}

    // 准入成功后，同一轮后续动作也能看到新的 PodGroup 阶段。
    bool enqueue(const std::string& id) {
        const auto* group = snapshot.pod_group(id);
        if (!group || group->phase() != PodGroupPhase::Pending || !cluster.enqueue(id)) {
            return false;
        }
        snapshot.mark_in_queue(id);
        return true;
    }

    bool job_ready(const Job& job, const PodGroup& group, int ready_members) const {
        return ready_plugin_ ? ready_plugin_->ready(job, group, ready_members)
                             : group.ready(ready_members);
    }

    bool predicate_fits(const Task& task, const Node& node) const { return predicate_ ? predicate_->fits(task, node) : node.available().fits(task.request()); }

    int node_score(const Task& task, const Node& node) const { return node_order_ ? node_order_->score(task, node) : 0; }

    Cluster& cluster;//引用，指向对应的cluster
    ClusterSnapshot snapshot;//当前轮次的快照
    // 一轮结束时只带走统计值，不保留指向集群对象的引用。
       RoundResult result;//当前轮次的统计结果

private:
    const JobReadyPlugin* ready_plugin_;
    const PredicatePlugin* predicate_;
    const NodeOrderPlugin* node_order_;
};
