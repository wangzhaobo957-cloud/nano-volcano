#pragma once

#include "scheduler/framework/snapshot.h"
#include <cstddef>

// 一轮结束时只带走统计值，不保留指向集群对象的引用。
struct RoundResult {
    std::size_t enqueued_jobs = 0;//入队作业数量
    std::size_t bound_tasks = 0;//绑定任务数量
    std::size_t rolled_back_tasks = 0;//回滚任务数量
};

// 每轮创建一次，所有阶段共享。当前使用单线程实时视图，尚未复制集群快照。
struct Session {
    explicit Session(Cluster& source) : cluster(source), snapshot(source) {}

    Cluster& cluster;//引用，指向对应的cluster
    ClusterSnapshot snapshot;
    RoundResult result;//当前轮次的统计结果
};
