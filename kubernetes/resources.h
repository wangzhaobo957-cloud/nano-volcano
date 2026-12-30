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
    std::string name;
    Resource guarantee{};
    Resource capability{};
    int weight = 1;
};

struct NodeResource {// //节点资源
    std::string name;
    Resource capacity{};
    std::string gpu_type = "generic";
    std::unordered_map<std::string, std::string> labels;
};

struct JobResource {// //job资源
    std::string name;
    int replicas = 1;
    int min_available = 1;
    Resource per_worker{};
    std::string queue = "default";
    int priority = 0;
    bool preemptible = true;
};

struct PodGroupResource {// //podgroup资源
    std::string name;
    std::string job_name;
    int min_member = 1;
    PodGroupPhase phase = PodGroupPhase::Pending;
};

struct PodResource {// //pod资源
    std::string name;
    std::string job_name;
    Resource request{};
    std::string gpu_type = "generic";
    std::string node_name;
    PodPhase phase = PodPhase::Pending;
};

} // namespace kubernetes
