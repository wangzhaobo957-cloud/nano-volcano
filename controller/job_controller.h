#pragma once

#include "store/cluster.h"

// JobController 先承担最小的两步生命周期：接收 Job，调谐出 PodGroup。
// Task 激活会在后续课程中从 Job 构造函数中拆出。
class JobController {
public:
    explicit JobController(Cluster& cluster) : cluster_(cluster) {}//构造函数，一个controller对应一个cluster

    bool submit(const JobSpec& spec) { return cluster_.submit_job(spec); }//向集群提交作业

    // 扫描尚未拥有 PodGroup 的 Job，创建对应的 Pending PodGroup。
    std::size_t sync() {//一次调谐所有作业
        std::size_t created = 0;//创建的作业数量
        for (const auto& [job_id, job] : cluster_.jobs()) {//遍历集群所有的Job
            if (cluster_.pod_group(job_id) == nullptr &&
                cluster_.create_pod_group(job_id)) {//为每个job创建一个pending的podgroup
                ++created;//创建成功
            }
            const PodGroup* group = cluster_.pod_group(job_id);//获取作业对应的podgroup，但是这个时候podgroup的状态是pending    
            if (group != nullptr && group->phase() == PodGroupPhase::InQueue) {//作业对应的podgroup是inqueue状态22
                cluster_.activate_job_tasks(job_id);//激活作业的任务
            }
        }
        return created;//返回创建的作业数量
    }

private:
    Cluster& cluster_;//引用，指向对应的cluster
};
