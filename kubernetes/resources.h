#pragma once

#include "api/resource.h"
#include <string>
#include <unordered_map>

namespace kubernetes {

enum class PodPhase {// //pod状态
    Pending,
    Running,
    Succeeded,
    Failed
};

enum class PodGroupPhase {// //podgroup状态     
    Pending,
    InQueue
};

struct QueueResource {// //队列资源
    std::string name;//队列名称
    Resource guarantee{};//队列保证资源
    Resource capability{};//队列能力资源
    int weight = 1;
};

struct NodeResource {// //节点资源
    std::string name;//节点名称
    Resource capacity{};//容量资源
    std::string gpu_type = "generic";
    std::unordered_map<std::string, std::string> labels;//标签
};

struct JobResource {// //job资源
    std::string name;//作业名称
    int replicas = 1;//副本数
    int min_available = 1;//最小可用任务数
    Resource per_worker{};//每个任务的资源
    std::string queue = "default";//队列名称
    int priority = 0;//优先级
    bool preemptible = true;//是否可抢占
};

struct PodGroupResource {// //podgroup资源
    std::string name;//podgroup名称
    std::string job_name;//作业名称
    int min_member = 1;//最小成员数
    PodGroupPhase phase = PodGroupPhase::Pending;//状态
};

struct PodResource {// //pod资源
    std::string name;//pod名称
    std::string job_name;//作业名称
    Resource request{};//请求资源
    std::string gpu_type = "generic";
    std::string node_name;//节点名称
    PodPhase phase = PodPhase::Pending;
};

} // namespace kubernetes
