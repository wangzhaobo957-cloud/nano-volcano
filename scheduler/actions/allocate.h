#pragma once

#include "scheduler/framework/action.h"
#include "scheduler/framework/statement.h"

class AllocateAction final : public Action {
public:
    // Gang Scheduling：只提交达到 PodGroup 最低成员数的临时分配。
    void execute(Session& session) const override {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {//遍历集群所有的job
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
};
