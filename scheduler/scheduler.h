#pragma once

#include "api/pod_group.h"
#include "scheduler/framework/statement.h"
#include "store/cluster.h"
#include <vector>
#include <cstddef>

// First Fit 调度器：为每个 Pending Task 选择按名称排序后遇到的第一个可用节点。
class Scheduler {
public:
    explicit Scheduler(Cluster& cluster) : cluster_(cluster) {}//构造函数，初始化集群引用

    // Enqueue 只做准入判断，不绑定任何 Task。这里用集群总空闲 GPU
    // 作为第一版的准入条件，真正的节点放置仍由 Gang 阶段负责。
    std::size_t enqueue_once() {
        std::size_t enqueued = 0;//成功入队的job数量
        for (const auto& [job_id, job] : cluster_.jobs()) {//遍历集群所有的job
            const PodGroup* group = cluster_.pod_group(job_id);
            if (group == nullptr || group->phase() != PodGroupPhase::Pending) {
                continue;
            }
            const int required =
                job.spec().min_available * job.spec().per_worker.gpu;//给每个task分配的gpu数量等于最小可用task数乘以每个task需要的gpu数量
            if (required <= cluster_.available_gpu() &&
                cluster_.enqueue(job_id)) {
                ++enqueued;//如果job入队成功，成功入队的job数量加1
            }
        }
        return enqueued;//返回成功入队的job数量
    }

    // 执行一轮调度，返回本轮成功绑定的 Task 数量。
    // Gang Scheduling：只提交达到 PodGroup 最低成员数的临时分配。
    std::size_t run_once_gang() {
        std::size_t committed = 0;

        for (const auto& [job_id, job] : cluster_.jobs()) {
            const PodGroup* group = cluster_.pod_group(job_id);
            if (group == nullptr || group->phase() != PodGroupPhase::InQueue) {
                continue;
            }
            int ready = 0;

            for (std::size_t index = 0; index < job.tasks().size(); ++index) {
                if (job.tasks()[index].status() == TaskStatus::Bound) {
                    ++ready;
                }
            }
            if (group->ready(ready)) {
                continue;
            }

            Statement statement(cluster_);
            for (std::size_t index = 0;
                 index < job.tasks().size() && !group->ready(ready);
                 ++index) {
                if (job.tasks()[index].status() != TaskStatus::Pending) {
                    continue;
                }

                for (const auto& [node_name, node] : cluster_.nodes()) {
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
                committed += statement.commit();
            } else {
                statement.discard();
            }
        }

        return committed;
    }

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
    Cluster& cluster_;//集群，每个集群有一个调度器，调度器负责调度作业中的任务到节点上
};
