#pragma once

#include "api/pod_group.h"
#include "scheduler/framework/statement.h"
#include "store/cluster.h"
#include "scheduler/framework/session.h"
#include <cstddef>

// First Fit 调度器：为每个 Pending Task 选择按名称排序后遇到的第一个可用节点。
class Scheduler {
public:
    explicit Scheduler(Cluster& cluster) : cluster_(cluster) {}//构造函数，初始化集群引用

    // 主入口：同一轮调度共享一份上下文，Controller 在轮次之间执行。
    RoundResult run_round() {
        Session session(cluster_);//创建一个session对象，用于存储当前轮次的上下文
        enqueue(session);
        allocate_gang(session);
        return session.result;
    }

    // 保留前几课的单阶段实验入口。
    std::size_t enqueue_once() {
        Session session(cluster_);
        enqueue(session);
        return session.result.enqueued_jobs;
    }

    std::size_t run_once_gang() {
        Session session(cluster_);
        allocate_gang(session);
        return session.result.bound_tasks;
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
    // Enqueue 只做准入判断，不绑定任何 Task。这里用集群总空闲 GPU
    // 作为第一版的准入条件，真正的节点放置仍由 Gang 阶段负责。
    static void enqueue(Session& session) {
        for (const auto& [job_id, job] : session.cluster.jobs()) {//遍历集群所有的job
            const PodGroup* group = session.snapshot.pod_group(job_id);//从快照读取
            if (group == nullptr || group->phase() != PodGroupPhase::Pending) {
                continue;//如果作业对应的podgroup不存在，或者podgroup不是pending状态，跳过
            }
            const long long required =//计算作业的最低GPU需求
                // 整组最低 GPU 需求
                1LL * group->min_member() * job.spec().per_worker.gpu; // 整组最低 GPU 需求
            if (required <= session.snapshot.available_gpu() &&
                session.cluster.enqueue(job_id)) {//入队列的时改podgroup，入队成功后，podgroup的状态会变成inqueue
                ++session.result.enqueued_jobs;//如果job入队成功，成功入队的job数量加1
            }
        }
    }

    // Gang Scheduling：只提交达到 PodGroup 最低成员数的临时分配。
    static void allocate_gang(Session& session) {
        for (const auto& [job_id, job] : session.cluster.jobs()) {//遍历集群所有的job
            const PodGroup* group = session.snapshot.pod_group(job_id);
            if (group == nullptr || group->phase() != PodGroupPhase::InQueue) {
                continue;//如果作业对应的podgroup不存在，或者podgroup不是inqueue状态，跳过
            }
            int ready = 0;//已绑定的任务数量

            for (std::size_t index = 0; index < job.tasks().size(); ++index) {
                if (job.tasks()[index].status() == TaskStatus::Bound) {
                    ++ready;//如果当前task是已绑定状态，已绑定的任务数量加1
                }
            }
            if (group->ready(ready)) {
                continue;//如果已绑定的任务数量大于等于最低成员数，跳过
            }

            Statement statement(session);
            for (std::size_t index = 0;
                 index < job.tasks().size() && !group->ready(ready);
                 ++index) {
                if (job.tasks()[index].status() != TaskStatus::Pending) {
                    continue;
                }

                for (const auto& [node_name, node] : session.snapshot.nodes()) {
                    if (!node.available().fits(job.tasks()[index].request())) {
                        continue;
                    }
                    if (statement.allocate(job_id, index, node_name)) {
                        ++ready;
                    }
                    break;
                }
            }

            if (group->ready(ready)) {
                session.result.bound_tasks += statement.commit();
            } else {
                session.result.rolled_back_tasks += statement.size();
                statement.discard();
            }
        }
    }

    Cluster& cluster_;//集群，每个集群有一个调度器，调度器负责调度作业中的任务到节点上
};
