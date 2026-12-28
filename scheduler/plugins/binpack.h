#pragma once

#include "scheduler/plugins/node_order.h"

// Binpack 优先选择放置后剩余 GPU 更少的节点。属于节点排序插件
// Predicate 已经保证 node.available() 能容纳 task，因此这里不会产生负余量。
class BinpackNodeOrderPlugin final : public NodeOrderPlugin {
public:
    int score(const Task& task, const Node& node) const override {
        return -(node.available().gpu - task.request().gpu);//返回剩余GPU数量最多的节点
    }
};
