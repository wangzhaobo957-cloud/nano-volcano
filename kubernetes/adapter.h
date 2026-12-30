#pragma once

#include "kubernetes/in_memory_api.h"
#include "store/cluster.h"

class KubernetesAdapter {//kubernetes适配器
public:
    KubernetesAdapter(kubernetes::InMemoryKubeApi& api, Cluster& cluster)
        : api_(api), cluster_(cluster) {}

    std::size_t import_queues() {
        std::size_t imported = 0;
        for (const auto& [name, queue] : api_.queues()) {
            if (cluster_.queue(name) != nullptr) continue;
            if (cluster_.create_queue({name, queue.guarantee, queue.capability, queue.weight})) {
                ++imported;
            }
        }
        return imported;
    }

    std::size_t import_nodes() {
        std::size_t imported = 0;
        for (const auto& [name, node] : api_.nodes()) {
            if (cluster_.nodes().find(name) != cluster_.nodes().end()) continue;
            if (cluster_.add_node(name, node.capacity, node.gpu_type, node.labels)) ++imported;
        }
        return imported;
    }

    std::size_t import_jobs() {
        std::size_t imported = 0;
        for (const auto& [name, job] : api_.jobs()) {
            if (cluster_.jobs().find(name) != cluster_.jobs().end()) continue;
            if (cluster_.submit_job({name, job.replicas, job.min_available, job.per_worker,
                                     job.queue, job.priority, job.preemptible})) {
                ++imported;
            }
        }
        return imported;
    }

    std::size_t import_resources() {
        const std::size_t queues = import_queues();
        const std::size_t nodes = import_nodes();
        const std::size_t jobs = import_jobs();
        return queues + nodes + jobs;
    }

    std::size_t export_controller_state() {
        std::size_t exported = 0;
        for (const auto& [job_id, group] : cluster_.pod_groups()) {
            kubernetes::PodGroupResource resource{
                job_id,
                job_id,
                group.min_member(),
                group.phase() == PodGroupPhase::InQueue
                    ? kubernetes::PodGroupPhase::InQueue
                    : kubernetes::PodGroupPhase::Pending};
            if (api_.upsert_pod_group(resource)) ++exported;
        }

        for (const auto& [job_id, job] : cluster_.jobs()) {
            for (const Task& task : job.tasks()) {
                kubernetes::PodResource resource{
                    task.id(),
                    job_id,
                    task.request(),
                    task.gpu_type(),
                    task.node_name(),
                    to_pod_phase(task.status())};
                if (api_.upsert_pod(resource)) ++exported;
            }
        }
        return exported;
    }

    std::size_t import_pod_status() {
        std::size_t changed = 0;
        for (const auto& [job_id, job] : cluster_.jobs()) {
            for (std::size_t index = 0; index < job.tasks().size(); ++index) {
                const Task& task = job.tasks()[index];
                const kubernetes::PodResource* pod = api_.pod(task.id());
                if (pod == nullptr) continue;
                if (pod->phase == kubernetes::PodPhase::Running &&
                    pod->node_name == task.node_name() &&
                    task.status() == TaskStatus::Bound &&
                    cluster_.start_task(job_id, index)) {
                    ++changed;
                } else if (pod->phase == kubernetes::PodPhase::Succeeded &&
                           task.status() == TaskStatus::Running &&
                           cluster_.finish_task(job_id, index, TaskStatus::Succeeded)) {
                    ++changed;
                } else if (pod->phase == kubernetes::PodPhase::Failed &&
                           task.status() == TaskStatus::Running &&
                           cluster_.finish_task(job_id, index, TaskStatus::Failed)) {
                    ++changed;
                }
            }
        }
        return changed;
    }

private:
    static kubernetes::PodPhase to_pod_phase(TaskStatus status) {
        switch (status) {
        case TaskStatus::Succeeded: return kubernetes::PodPhase::Succeeded;
        case TaskStatus::Failed: return kubernetes::PodPhase::Failed;
        case TaskStatus::Running: return kubernetes::PodPhase::Running;
        case TaskStatus::Pending:
        case TaskStatus::Bound:
            return kubernetes::PodPhase::Pending;
        }
        return kubernetes::PodPhase::Pending;
    }

    kubernetes::InMemoryKubeApi& api_;
    Cluster& cluster_;
};
