#pragma once
#include "api/node.h"
#include "api/task.h"
#include <algorithm>

// 将每种资源的剩余比例换算到同一尺度，再合并成节点分数。
// 容量为 0 的维度不参与计算，兼容前面课程的 GPU-only 节点。
inline int remaining_resource_ratio_score(const Task& task, const Node& node) {
    const Resource available = node.available();
    const Resource capacity = node.capacity();
    const Resource request = task.request();
    long long score = 0;

    const auto add_ratio = [&score](int capacity_value, int available_value, int request_value) {
        if (capacity_value <= 0 || request_value <= 0) return;
        const int remaining = std::max(0, available_value - request_value);
        score += 1000LL * remaining / capacity_value;
    };
    add_ratio(capacity.gpu, available.gpu, request.gpu);
    add_ratio(capacity.cpu, available.cpu, request.cpu);
    add_ratio(capacity.memory, available.memory, request.memory);
    return static_cast<int>(score);
}
class NodeOrderPlugin {
public:
    virtual ~NodeOrderPlugin() = default;
    virtual int score(const Task&, const Node&) const = 0;
};
class FirstFitNodeOrderPlugin final : public NodeOrderPlugin {
public:
    int score(const Task&, const Node&) const override { return 0; }
};
