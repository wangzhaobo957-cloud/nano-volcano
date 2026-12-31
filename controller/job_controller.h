#pragma once

#include "store/cluster.h"

// JobController 先承担最小的两步生命周期：接收 Job，调谐出 PodGroup。
// Task 激活会在后续课程中从 Job 构造函数中拆出。
class JobController {
public:
    explicit JobController(Cluster& cluster) : cluster_(cluster) {}//构造函数，一个controller对应一个cluster

    bool submit(const JobSpec& spec) { return cluster_.submit_job(spec); }//向集群提交作业

    // 处理单个 WorkQueue key 对应的 Job。重复调谐保持幂等。
    bool sync_job(const std::string& job_id) {
        auto job = cluster_.jobs().find(job_id);//查找作业
        if (job == cluster_.jobs().end()) return false;//如果作业不存在，返回false
        if (cluster_.pod_group(job_id) == nullptr) {
            cluster_.create_pod_group(job_id);//如果作业没有podgroup，创建一个pending的podgroup
        }
        const PodGroup* group = cluster_.pod_group(job_id);//查找podgroup
        if (group != nullptr && group->phase() == PodGroupPhase::InQueue) {
            cluster_.activate_job_tasks(job_id);//如果podgroup存在，且状态为inqueue，激活作业的任务
        }
        return true;//返回true
    }

    // 扫描尚未拥有 PodGroup 的 Job，创建对应的 Pending PodGroup。
    std::size_t sync() {//一次调谐所有作业
        std::size_t created = 0;//创建的作业数量
        for (const auto& [job_id, job] : cluster_.jobs()) {//遍历集群所有的Job
            const bool had_group = cluster_.pod_group(job_id) != nullptr;
            if (sync_job(job_id) && !had_group && cluster_.pod_group(job_id) != nullptr) {//为每个job创建一个pending的podgroup
                ++created;//创建成功
            }
        }
        return created;//返回创建的作业数量
    }

private:
    Cluster& cluster_;//引用，指向对应的cluster
};
