#pragma once

#include "scheduler/framework/action.h"
#include <string>

// Queue guarantee 不足时，回收其他 Queue 超出自身 guarantee 的低优先级 Task。
class ReclaimAction final : public Action {
public:
    void execute(Session& session) const override {
        for (const auto& [job_id, job] : session.snapshot.jobs()) {//遍历Job
            const PodGroup* group = session.snapshot.pod_group(job_id);//拿到Job对应的PodGroup
            const Queue* target_queue = session.snapshot.queue(job.spec().queue);//拿到Job对应的Queue
            if (group == nullptr || group->phase() != PodGroupPhase::InQueue ||//如果PodGroup不存在，或者PodGroup不在队列中，或者Queue不存在，或者Queue资源不足
                target_queue == nullptr || !target_queue->below_guarantee()) {//对于这个的理解是如果你这个队列都超过guarantee，就不应该去回收别的对立饿了
                continue;
            }
            for (const Task& task : job.tasks()) {
                if (task.status() != TaskStatus::Pending) continue;
                const auto victim = find_victim(session, job);
                if (victim.first.empty()) break;
                if (session.release_task(victim.first, victim.second,
                                         EventType::TaskReclaimed,
                                         "queue guarantee recovery")) {
                    ++session.result.reclaimed_tasks;
                }
                if (!session.snapshot.queue(job.spec().queue)->below_guarantee()) break;
            }
        }
    }

private:
    static std::pair<std::string, std::size_t> find_victim(const Session& session,//找到一个 victim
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
