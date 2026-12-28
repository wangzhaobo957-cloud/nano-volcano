#pragma once

#include "scheduler/plugins/node_order.h"

// Spread 优先选择放置后剩余 GPU 更多的节点。属于节点排序插件
// 这样任务会尽量分散，避免过早把资源集中到少数节点。
class SpreadNodeOrderPlugin final : public NodeOrderPlugin {
public:
    int score(const Task& task, const Node& node) const override {
        return remaining_resource_ratio_score(task, node);
    }
};
