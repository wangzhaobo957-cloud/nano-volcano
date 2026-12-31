#pragma once

#include "scheduler/framework/snapshot.h"
#include "scheduler/plugins/job_ready.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/node_order.h"
#include "scheduler/plugins/queue_order.h"
#include <cstddef>
#include <string>
#include <utility>

// 一轮结束时只带走统计值，不保留指向集群对象的引用。
struct RoundResult {
    std::size_t enqueued_jobs = 0;//入队作业数量
    std::size_t bound_tasks = 0;//绑定任务数量
    std::size_t rolled_back_tasks = 0;//回滚任务数量
    std::size_t preempted_tasks = 0;//因优先级抢占释放的任务数量
    std::size_t reclaimed_tasks = 0;//因 Queue guarantee 回收的任务数量
};

// 每轮创建一次，所有阶段共享。调度决策读取本轮快照。
struct Session {//会话对象
    explicit Session(Cluster& source, const JobReadyPlugin* ready_plugin = nullptr,
                     const PredicatePlugin* predicate = nullptr,
                     const NodeOrderPlugin* node_order = nullptr,
                     const QueueOrderPlugin* queue_order = nullptr,
                     std::size_t round = 0)
        : cluster(source), snapshot(source), ready_plugin_(ready_plugin), predicate_(predicate),
          node_order_(node_order), queue_order_(queue_order) {
        if (round != 0) cluster.set_event_round(round);
    }

    // 准入成功后，同一轮后续动作也能看到新的 PodGroup 阶段。
    bool enqueue(const std::string& id) {
        const auto* group = snapshot.pod_group(id);//快照中找到对应的podgroup对象
        if (!group || group->phase() != PodGroupPhase::Pending || !cluster.enqueue(id)) {
            return false;
        }
        snapshot.mark_in_queue(id);//快照中将podgroup的phase设置为in_queue
        return true;
    }

    bool job_ready(const Job& job, const PodGroup& group, int ready_members) const {
        return ready_plugin_ ? ready_plugin_->ready(job, group, ready_members)
                             : group.ready(ready_members);
    }

    bool predicate_fits(const Task& task, const Node& node) const { return predicate_ ? predicate_->fits(task, node) : node.available().fits(task.request()); }

    int node_score(const Task& task, const Node& node) const { return node_order_ ? node_order_->score(task, node) : 0; }

    int queue_score(const Queue& queue) const { return queue_order_ ? queue_order_->score(queue) : 0; }

    bool queue_fits(const Job& job, const Resource& request) const {
        const Queue* queue = snapshot.queue(job.spec().queue);
        return queue != nullptr && queue->can_allocate(request);
    }

    bool release_task(const std::string& job_id, std::size_t index,
                      EventType event_type = EventType::TaskReleased,
                      std::string reason = {}) {
        if (!cluster.release(job_id, index, event_type, std::move(reason))) return false;
        return snapshot.release(job_id, index);//释放任务
    }

    bool start_task(const std::string& job_id, std::size_t index) {
        if (!cluster.start_task(job_id, index)) return false;
        return snapshot.start_task(job_id, index);
    }

    bool finish_task(const std::string& job_id, std::size_t index,
                     TaskStatus terminal_status) {
        if (!cluster.finish_task(job_id, index, terminal_status)) return false;
        return snapshot.finish_task(job_id, index, terminal_status);
    }

    Cluster& cluster;//引用，指向对应的cluster
    ClusterSnapshot snapshot;//当前轮次的快照
    // 一轮结束时只带走统计值，不保留指向集群对象的引用。
       RoundResult result;//当前轮次的统计结果

private:
    const JobReadyPlugin* ready_plugin_;//作业就绪插件
    // 作业就绪插件负责判断作业是否就绪，是否可以绑定任务。
    const PredicatePlugin* predicate_;//任务是否符合节点资源的插件
    // 任务是否符合节点资源的插件负责判断任务是否符合节点资源，是否可以绑定任务。
    const NodeOrderPlugin* node_order_;//节点排序插件
    // 节点排序插件负责根据任务和节点的资源情况，计算节点的分数，用于选择节点。
    const QueueOrderPlugin* queue_order_;//队列排序插件
    // 队列排序插件负责根据作业和队列的资源情况，计算队列的分数，用于选择队列。
};
