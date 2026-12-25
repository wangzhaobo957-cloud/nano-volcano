#pragma once

#include "scheduler/framework/action.h"

// 入队只检查整组最低 GPU 总量，具体节点留给 Allocate 选择。
class EnqueueAction final : public Action {
public:
    void execute(Session& session) const override {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {
            const auto* group = session.snapshot.pod_group(job_id);//找到对应的job的podgroup
            if (!group || group->phase() != PodGroupPhase::Pending) {//如果podgroup不存在，或者phase不是pending，就跳过
                continue;
            }
            const auto required = 1LL * group->min_member() * job.spec().per_worker.gpu;
            if (required <= session.snapshot.available_gpu() && session.enqueue(job_id)) {
                ++session.result.enqueued_jobs;//注意，这里并没有改变podgroup的phase,状态变更是controller调谐完成的
            }
        }
    }
};
