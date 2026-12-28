#include "controller/job_controller.h"
#include "scheduler/actions/allocate.h"
#include "scheduler/framework/session.h"
#include "scheduler/plugins/predicate.h"
#include "scheduler/plugins/spread.h"
#include <cassert>
#include <iostream>

int main() {
    Cluster cluster;//创建集群
    cluster.add_node("large", {8});//添加large节点，有8张GPU
    cluster.add_node("small", {4});//添加small节点，有4张GPU

    JobController controller(cluster);
    controller.submit({"train", 1, 1, {2}});
    controller.sync();//为每个job创建podgroup   
    cluster.enqueue("train");//将作业train加入队列
    controller.sync();//激活Job的task

    GpuTypePredicatePlugin predicate;
    SpreadNodeOrderPlugin spread;//插件
    Session session(cluster, nullptr, &predicate, &spread);
    AllocateAction allocate;
    allocate.execute(session);

    // large 放置后剩余 6 卡，small 放置后剩余 2 卡，Spread 应选择 large。
    assert(session.result.bound_tasks == 1);
    assert(cluster.jobs().at("train").tasks()[0].node_name() == "large");
    assert(cluster.nodes().at("large").available().gpu == 6);
    assert(cluster.nodes().at("small").available().gpu == 4);

    std::cout << "Spread NodeOrder 选择最多剩余 GPU 节点测试通过\n";
}
