#include "controller/job_controller.h"
#include "kubernetes/adapter.h"
#include "kubernetes/controller_worker.h"
#include "kubernetes/informer.h"
#include "scheduler/scheduler.h"
#include <cassert>
#include <iostream>

int main() {
    kubernetes::InMemoryKubeApi api;
    assert(api.create_node({"node-a", {4}, "A100", {}}));
    assert(api.create_job({"train", 1, 1, {4}, "default", 0, true}));

    Cluster cluster;
    KubernetesAdapter adapter(api, cluster);
    assert(adapter.import_nodes() == 1);

    JobController controller(cluster);
    kubernetes::WorkQueue job_queue;
    kubernetes::JobControllerWorker job_worker(controller, job_queue);
    kubernetes::FakeInformer<kubernetes::JobResource> job_informer;
    job_informer.set_add_handler([&](const std::string& key, const kubernetes::JobResource&) {
        adapter.import_jobs();
        job_worker.enqueue(key);
    });
    job_informer.set_update_handler(
        [&](const std::string& key, const kubernetes::JobResource&, const kubernetes::JobResource&) {
            adapter.import_jobs();
            job_worker.enqueue(key);
        });

    job_informer.add("default/train", api.jobs().at("train"));
    job_informer.update("default/train", api.jobs().at("train"));
    assert(job_queue.size() == 1); // Add + Update 合并成一个待处理 key
    assert(job_worker.process_next());
    assert(job_queue.empty());
    assert(cluster.pod_group("train") != nullptr);
    assert(!job_worker.process_next());

    Scheduler scheduler(cluster);
    scheduler.run_round();
    adapter.export_controller_state();
    controller.sync();
    adapter.export_controller_state();
    scheduler.run_round();
    adapter.export_controller_state();

    kubernetes::WorkQueue pod_queue;
    kubernetes::PodStatusWorker pod_worker(adapter, pod_queue);
    kubernetes::FakeInformer<kubernetes::PodResource> pod_informer;
    const std::string pod_key = "default/train-worker-0";
    pod_informer.add(pod_key, api.pods().at("train-worker-0"));
    pod_informer.set_update_handler(
        [&](const std::string& key, const kubernetes::PodResource&, const kubernetes::PodResource&) {
            pod_worker.enqueue(key);
        });

    assert(api.update_pod_status("train-worker-0", kubernetes::PodPhase::Running));
    assert(pod_informer.update(pod_key, api.pods().at("train-worker-0")));
    assert(pod_queue.size() == 1);
    assert(pod_worker.process_next());
    assert(cluster.jobs().at("train").tasks()[0].status() == TaskStatus::Running);

    // 处理期间再次到达的更新会在 done 后重新排队。
    pod_queue.add(pod_key);
    std::string processing_key;
    assert(pod_queue.get(processing_key));
    pod_queue.add(pod_key);
    pod_queue.done(processing_key);
    assert(pod_queue.size() == 1);
    assert(pod_queue.get(processing_key));
    pod_queue.done(processing_key);

    std::cout << "Informer 事件、WorkQueue 去重和 Worker 调谐测试通过\n";
}
