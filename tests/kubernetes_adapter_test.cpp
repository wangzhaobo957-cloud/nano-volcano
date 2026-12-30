#include "controller/job_controller.h"
#include "kubernetes/adapter.h"
#include "scheduler/scheduler.h"
#include <cassert>
#include <iostream>

int main() {
    kubernetes::InMemoryKubeApi api;
    assert(api.create_node({"node-a", {4}, "A100", { {"pool", "gpu"} }}));
    assert(api.create_job({"train", 1, 1, {4}, "default", 0, true}));

    Cluster cluster;
    KubernetesAdapter adapter(api, cluster);
    assert(adapter.import_resources() == 2); // Node + Job，default Queue 已自动存在
    assert(cluster.nodes().at("node-a").gpu_type() == "A100");

    JobController controller(cluster);
    assert(controller.sync() == 1); // Cluster 创建 PodGroup
    assert(adapter.export_controller_state() == 1);
    assert(api.pod_groups().at("train").phase == kubernetes::PodGroupPhase::Pending);

    Scheduler scheduler(cluster);
    scheduler.run_round(); // Enqueue
    adapter.export_controller_state();
    assert(api.pod_groups().at("train").phase == kubernetes::PodGroupPhase::InQueue);

    controller.sync(); // Controller 看到 InQueue 后激活 Task
    adapter.export_controller_state();
    assert(api.pods().at("train-worker-0").phase == kubernetes::PodPhase::Pending);

    scheduler.run_round(); // Allocate
    adapter.export_controller_state();
    assert(api.pods().at("train-worker-0").node_name == "node-a");
    assert(api.pods().at("train-worker-0").phase == kubernetes::PodPhase::Pending);

    assert(api.update_pod_status("train-worker-0", kubernetes::PodPhase::Running));
    assert(adapter.import_pod_status() == 1);
    assert(cluster.jobs().at("train").tasks()[0].status() == TaskStatus::Running);

    assert(api.update_pod_status("train-worker-0", kubernetes::PodPhase::Succeeded));
    assert(adapter.import_pod_status() == 1);
    assert(cluster.jobs().at("train").status() == JobStatus::Succeeded);
    assert(cluster.nodes().at("node-a").available().gpu == 4);

    adapter.export_controller_state();
    assert(api.pods().at("train-worker-0").phase == kubernetes::PodPhase::Succeeded);
    assert(api.pods().at("train-worker-0").node_name.empty());

    std::cout << "Kubernetes 风格资源导入、Pod 导出和状态回写测试通过\n";
}
