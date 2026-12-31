#pragma once

#include "controller/job_controller.h"
#include "kubernetes/adapter.h"
#include "kubernetes/work_queue.h"

namespace kubernetes {

class JobControllerWorker {
public:
    JobControllerWorker(JobController& controller, WorkQueue& queue)
        : controller_(controller), queue_(queue) {}

    void enqueue(const std::string& key) { queue_.add(key); }

    bool process_next() {
        std::string key;
        if (!queue_.get(key)) return false;
        const std::string job_name = resource_name_from_key(key);
        controller_.sync_job(job_name);
        queue_.done(key);
        return true;
    }

    std::size_t run(std::size_t max_items) {
        std::size_t processed = 0;
        while (processed < max_items && process_next()) ++processed;
        return processed;
    }

private:
    JobController& controller_;//作业控制器
    WorkQueue& queue_;//工作队列
};

class PodStatusWorker {
public:
    PodStatusWorker(KubernetesAdapter& adapter, WorkQueue& queue)
        : adapter_(adapter), queue_(queue) {}

    void enqueue(const std::string& key) { queue_.add(key); }

    bool process_next() {
        std::string key;
        if (!queue_.get(key)) return false;
        adapter_.import_pod_status(resource_name_from_key(key));
        queue_.done(key);
        return true;
    }

    std::size_t run(std::size_t max_items) {
        std::size_t processed = 0;
        while (processed < max_items && process_next()) ++processed;
        return processed;
    }

private:
    KubernetesAdapter& adapter_;//Kubernetes适配器
    WorkQueue& queue_;//工作队列
};

} // namespace kubernetes
