#pragma once

#include "scheduler/framework/snapshot.h"
#include <cstddef>

// 一轮结束时只带走统计值，不保留指向集群对象的引用。
struct RoundResult {
    std::size_t enqueued_jobs = 0;//入队作业数量
    std::size_t bound_tasks = 0;//绑定任务数量
    std::size_t rolled_back_tasks = 0;//回滚任务数量
};

// 每轮创建一次，所有阶段共享。调度决策读取本轮快照。
struct Session {//会话对象
    explicit Session(Cluster& source) : cluster(source), snapshot(source) {}

    // 准入成功后，同一轮后续动作也能看到新的 PodGroup 阶段。
    bool enqueue(const std::string& id) {
        const auto* group = snapshot.pod_group(id);
        if (!group || group->phase() != PodGroupPhase::Pending || !cluster.enqueue(id)) {
            return false;
        }
        snapshot.mark_in_queue(id);
        return true;
    }

    Cluster& cluster;//引用，指向对应的cluster
    ClusterSnapshot snapshot;//当前轮次的快照
    // 一轮结束时只带走统计值，不保留指向集群对象的引用。
       RoundResult result;//当前轮次的统计结果
};
