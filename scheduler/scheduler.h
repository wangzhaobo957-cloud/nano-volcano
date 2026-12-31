#pragma once

#include "scheduler/actions/allocate.h"
#include "scheduler/actions/enqueue.h"
#include "scheduler/actions/preempt.h"
#include "scheduler/actions/reclaim.h"
#include "scheduler/plugins/gang.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/node_order.h"
#include "scheduler/plugins/queue_order.h"
#include <functional>
#include <initializer_list>

class Scheduler {
public:
    explicit Scheduler(Cluster& cluster) : cluster_(cluster) {}

    // 默认顺序：先准入，再尝试成组分配。
    RoundResult run_round() {
        return run_round({enqueue_, reclaim_, preempt_, allocate_});//默认顺序：准入、回收、抢占、成组分配。
    }

    // 动作由调用方持有，调度器只在本轮借用它们。
    RoundResult run_round(std::initializer_list<std::reference_wrapper<const Action>> actions) {//入参传action列表
        const std::size_t round = ++round_;//调度轮次加1
        cluster_.set_event_round(round);//设置当前调度轮次
        cluster_.record_event({.round = round, .type = EventType::RoundStarted});//记录当前调度轮次的开始事件
        //一次调度创建一次session,session里面有集群快照传入，插件
        Session session(cluster_, &gang_, &predicate_, &node_order_, &queue_order_, round);//一次调度创建一个session，来代表这个调度的生命上下文信息，也就是集群快照结果
        for (const Action& action : actions) {//遍历所有的动作
            action.execute(session);//执行当前动作
        }
        cluster_.record_event({.round = round, .type = EventType::RoundFinished});//记录当前调度轮次的结束事件
        return session.result;
    }

    // 保留前几课的单阶段实验入口。
    std::size_t enqueue_once() {
        return run_round({enqueue_}).enqueued_jobs;
    }

    std::size_t run_once_gang() {
        return run_round({allocate_}).bound_tasks;
    }

    // 第七课的 First Fit 对照实验，跳过准入和成组检查。
    std::size_t run_once() {
        std::size_t allocated = 0;//成功绑定的任务数量

        // Cluster 的 map 按 Job ID 排序，保证实验结果可重复。
        for (const auto& [job_id, job] : cluster_.jobs()) {
            for (std::size_t index = 0; index < job.tasks().size(); ++index) {//每个Job都有对应的task，每个task都有对应的index
                const Task& task = job.tasks()[index];//获取当前task
                if (task.status() != TaskStatus::Pending) {//如果当前task不是pending状态，跳过
                    continue;
                }

                // Node 的 map 也按节点名称排序，这就是 First Fit 的遍历顺序。,如果task不是Pending，那么就要进行节点的遍历
                for (const auto& [node_name, node] : cluster_.nodes()) {//遍历所有节点
                    if (!node.available().fits(task.request())) {//如果当前节点的资源不足，跳过
                        continue;
                    }
                    if (cluster_.allocate(job_id, index, node_name)) {
                        ++allocated;//绑定成功，成功绑定的任务数量加1
                    }
                    break;//绑定成功，跳出节点遍历
                }
            }
        }

        return allocated;
    }

private:
    Cluster& cluster_;
    EnqueueAction enqueue_;
    ReclaimAction reclaim_;
    PreemptAction preempt_;
    AllocateAction allocate_;
    GangPlugin gang_;
    GpuTypePredicatePlugin predicate_;
    FirstFitNodeOrderPlugin node_order_;
    WeightedQueueOrderPlugin queue_order_;
    std::size_t round_ = 0;//调度轮次
};
