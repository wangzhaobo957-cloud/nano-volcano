#pragma once

#include "scheduler/framework/action.h"
#include "scheduler/framework/statement.h"
#include <algorithm>
#include <limits>
#include <string>
#include <vector>

class AllocateAction final : public Action {
public:
    // Gang Scheduling：只提交达到 PodGroup 最低成员数的临时分配。
    void execute(Session& session) const override {
        std::vector<std::string> job_ids;
        job_ids.reserve(session.snapshot.jobs().size());
        for (const auto& [job_id, job] : session.snapshot.jobs()) {
            job_ids.push_back(job_id);
        }
        std::sort(job_ids.begin(), job_ids.end(), [&session](const std::string& left,
                                                            const std::string& right) {
            const Job& left_job = session.snapshot.jobs().at(left);
            const Job& right_job = session.snapshot.jobs().at(right);
            const Queue* left_queue = session.snapshot.queue(left_job.spec().queue);
            const Queue* right_queue = session.snapshot.queue(right_job.spec().queue);
            const int left_score = left_queue ? session.queue_score(*left_queue) : std::numeric_limits<int>::min();
            const int right_score = right_queue ? session.queue_score(*right_queue) : std::numeric_limits<int>::min();
            return left_score == right_score ? left < right : left_score > right_score;
        });

        for (const std::string& job_id : job_ids) {
            const auto& job = session.snapshot.jobs().at(job_id);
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
            if (session.job_ready(job, *group, ready)) {
                continue;//如果已绑定的任务数量大于等于最低成员数，跳过
            }
            if (!session.queue_fits(job, job.spec().per_worker)) {
                continue;
            }

            Statement statement(session);
            for (std::size_t index = 0;
                 index < job.tasks().size() && !session.job_ready(job, *group, ready);
                 ++index) {
                if (job.tasks()[index].status() != TaskStatus::Pending) {
                    continue;
                }

                const std::string* selected = nullptr;
                int best_score = std::numeric_limits<int>::min();
                for (const auto& [node_name, node] : session.snapshot.nodes()) {
                    if (!session.predicate_fits(job.tasks()[index], node)) continue;
                    const int score = session.node_score(job.tasks()[index], node);
                    if (selected == nullptr || score > best_score) {
                        selected = &node_name;
                        best_score = score;
                    }
                }
                if (selected != nullptr && statement.allocate(job_id, index, *selected)) {
                    ++ready;
                }
            }

            // 达到门槛后，提交仍可能因实时资源变化而失败。
            const auto reserved = statement.size();
            if (session.job_ready(job, *group, ready)) {
                const auto committed = statement.commit();
                session.result.bound_tasks += committed;
                session.result.rolled_back_tasks += reserved - committed;
            } else {
                statement.discard();
                session.result.rolled_back_tasks += reserved;
            }
        }
    }
};
