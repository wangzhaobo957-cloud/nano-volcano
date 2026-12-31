#pragma once

#include "scheduler/framework/action.h"

// 入队只检查整组最低资源总量，具体节点留给 Allocate 选择。这里的入队列都是快照
class EnqueueAction final : public Action {
public:
    void execute(Session& session) const override {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {
            const auto* group = session.snapshot.pod_group(job_id);//找到对应的job的podgroup
            if (!group || group->phase() != PodGroupPhase::Pending) {//如果podgroup不存在，或者phase不是pending，就跳过
                continue;
            }
            const Resource worker = job.spec().per_worker;//每个worker的资源需求
            const int members = group->min_member();//podgroup的最小成员数

            const Resource required{//需要申请的资源
                worker.gpu * members,
                worker.cpu * members,
                worker.memory * members};
            const bool enough_now = session.snapshot.available_resource().fits(required);//当前是否有足够的资源
            const bool priority_admission = job.spec().priority > 0 &&
                                            session.snapshot.capacity_resource().fits(required);
            if ((enough_now || priority_admission) && session.enqueue(job_id)) {
                ++session.result.enqueued_jobs;//注意，这里并没有改变podgroup的phase,状态变更是controller调谐完成的
            }
        }
    }
};
