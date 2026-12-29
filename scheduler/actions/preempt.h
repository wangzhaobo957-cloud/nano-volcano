#pragma once

#include "scheduler/framework/action.h"
#include <limits>
#include <string>

// 抢占低优先级 Job 的 Bound Task，为高优先级 Pending Task 腾出节点资源。
class PreemptAction final : public Action {
public:
    void execute(Session& session) const override {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {//遍历这次调谐的Job
            const PodGroup* group = session.snapshot.pod_group(job_id);//拿到快照中对应Job的PodGroup对象
            if (group == nullptr || group->phase() != PodGroupPhase::InQueue ||//podgroup等于空活着阶段不是入队列
                !session.queue_fits(job, job.spec().per_worker)) {
                continue;//直接跳过该podgroup
            }

            for (std::size_t index = 0; index < job.tasks().size(); ++index) {//遍历Job的task
                const Task& task = session.snapshot.jobs().at(job_id).tasks()[index];
                if (task.status() != TaskStatus::Pending) continue;
                while (!has_candidate(session, task, job)) {
                    const auto victim = find_victim(session, job);
                    if (victim.first.empty() ||
                        !session.release_task(victim.first, victim.second,
                                              EventType::TaskPreempted,
                                              "lower priority victim")) {
                        break;
                    }
                    ++session.result.preempted_tasks;
                }
            }
        }
    }

private:
    static bool has_candidate(const Session& session, const Task& task, const Job& job) {//判断是否有候选节点
        if (!session.queue_fits(job, task.request())) return false;
        for (const auto& [node_name, node] : session.snapshot.nodes()) {
            if (session.predicate_fits(task, node)) return true;
        }
        return false;
    }

    static std::pair<std::string, std::size_t> find_victim(const Session& session,
                                                            const Job& target) {//找到目标Job的Bound Task
        std::string selected_id;
        std::size_t selected_index = 0;
        int selected_priority = std::numeric_limits<int>::max();
        for (const auto& [job_id, job] : session.snapshot.jobs()) {
            if (job.spec().priority >= target.spec().priority || !job.spec().preemptible) continue;
            for (std::size_t index = 0; index < job.tasks().size(); ++index) {
                if (job.tasks()[index].status() != TaskStatus::Bound) continue;
                if (selected_id.empty() || job.spec().priority < selected_priority ||
                    (job.spec().priority == selected_priority &&
                     (job_id < selected_id || (job_id == selected_id && index < selected_index)))) {
                    selected_id = job_id;
                    selected_index = index;
                    selected_priority = job.spec().priority;
                }
            }
        }
        return {selected_id, selected_index};
    }
};
