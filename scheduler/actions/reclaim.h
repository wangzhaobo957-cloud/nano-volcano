#pragma once

#include "scheduler/framework/action.h"
#include <string>

// Queue guarantee 不足时，回收其他 Queue 超出自身 guarantee 的低优先级 Task。
class ReclaimAction final : public Action {
public:
    void execute(Session& session) const override {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {
            const PodGroup* group = session.snapshot.pod_group(job_id);
            const Queue* target_queue = session.snapshot.queue(job.spec().queue);
            if (group == nullptr || group->phase() != PodGroupPhase::InQueue ||
                target_queue == nullptr || !target_queue->below_guarantee()) {
                continue;
            }
            for (const Task& task : job.tasks()) {
                if (task.status() != TaskStatus::Pending) continue;
                const auto victim = find_victim(session, job);
                if (victim.first.empty()) break;
                if (session.release_task(victim.first, victim.second)) {
                    ++session.result.reclaimed_tasks;
                }
                if (!session.snapshot.queue(job.spec().queue)->below_guarantee()) break;
            }
        }
    }

private:
    static std::pair<std::string, std::size_t> find_victim(const Session& session,
                                                            const Job& target) {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {
            if (job.spec().queue == target.spec().queue || !job.spec().preemptible) continue;
            const Queue* victim_queue = session.snapshot.queue(job.spec().queue);
            if (victim_queue == nullptr || !victim_queue->above_guarantee() ||
                job.spec().priority > target.spec().priority) continue;
            for (std::size_t index = 0; index < job.tasks().size(); ++index) {
                if (job.tasks()[index].status() == TaskStatus::Bound) {
                    return {job_id, index};
                }
            }
        }
        return {};
    }
};
