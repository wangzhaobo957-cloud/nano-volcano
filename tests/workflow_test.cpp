#include "controller/job_controller.h"
#include "kubernetes/adapter.h"
#include "scheduler/scheduler.h"
#include <cassert>

int main() {

    //模块一，组件初始化
    kubernetes::InMemoryKubeApi api;//创建内存Kube API，这个里面保存了所有的资源
    Cluster cluster;//保存调度器内部的集群状态
    KubernetesAdapter adapter(api, cluster);//在API对象和集群对象同步数据
    JobController controller(cluster);//管理Job，创建podgroup和task
    Scheduler scheduler(cluster);//调度器


    
    // 提交 Job 时，只有作业的需求，还没有 PodGroup 和 Task。
    api.create_node({"node-a", {4}, "A100", {}});
    api.create_node({"node-b", {2}, "A100", {}});
    api.create_job({
        .name = "test-job",
        .replicas = 3,
        .min_available = 3,
        .per_worker = {.gpu = 2},
    });
    adapter.import_resources();//导入所有资源从api到cluster

    const Job& job = cluster.jobs().at("test-job");//查找job是否存在
    assert(cluster.pod_group("test-job") == nullptr);//如果podgroup不存在，返回nullptr
    assert(job.tasks().empty());//如果job没有任务，返回true

    // 第一次调谐，Controller 创建 PodGroup。
    controller.sync_job("test-job");
    const PodGroup& group = cluster.pod_groups().at("test-job");
    assert(group.min_member() == 3);
    assert(group.phase() == PodGroupPhase::Pending);
    assert(job.tasks().empty());

    // 第一轮调度，整组需要 6 张卡，可以入队。
    const auto first = scheduler.run_round();
    assert(first.enqueued_jobs == 1);
    assert(group.phase() == PodGroupPhase::InQueue);
    assert(first.bound_tasks == 0);
    assert(job.tasks().empty());

    // 第二次调谐，Controller 看到 InQueue，创建 Task 并导出为 Pod。
    controller.sync_job("test-job");
    adapter.export_controller_state();
    assert(job.tasks().size() == 3);
    assert(api.pods().size() == 3);
    for (const Task& task : job.tasks()) {
        assert(task.status() == TaskStatus::Pending);
        assert(api.pods().at(task.id()).node_name.empty());
    }

    // 第二轮调度，3 个 Worker 整组绑定。Pod 还在等待启动。
    const auto second = scheduler.run_round();
    adapter.export_controller_state();
    assert(second.bound_tasks == 3);
    assert(cluster.available_gpu() == 0);
    for (const Task& task : job.tasks()) {
        const auto& pod = api.pods().at(task.id());
        assert(task.status() == TaskStatus::Bound);
        assert(!task.node_name().empty());
        assert(pod.node_name == task.node_name());
        assert(pod.phase == kubernetes::PodPhase::Pending);
    }

    // 模拟 Kubelet 上报运行状态，运行期间仍占用 GPU。
    for (const Task& task : job.tasks()) {
        api.update_pod_status(task.id(), kubernetes::PodPhase::Running);
        adapter.import_pod_status(task.id());
        assert(task.status() == TaskStatus::Running);
    }
    assert(cluster.available_gpu() == 0);

    // 每个 Worker 完成时归还自己的资源。
    for (const Task& task : job.tasks()) {
        api.update_pod_status(task.id(), kubernetes::PodPhase::Succeeded);
        adapter.import_pod_status(task.id());
        assert(task.status() == TaskStatus::Succeeded);
    }
    assert(job.status() == JobStatus::Succeeded);
    assert(cluster.available_gpu() == 6);
    assert(cluster.queues().at("default").allocated().gpu == 0);
}
