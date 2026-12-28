#pragma once

#include "api/node.h"
#include "api/task.h"
//节点过滤插件，用于判断节点是否符合任务的需求
class PredicatePlugin {
public:
    virtual ~PredicatePlugin() = default;
    virtual bool fits(const Task& task, const Node& node) const = 0;
};

class ResourcePredicatePlugin final : public PredicatePlugin {
public:
    bool fits(const Task& task, const Node& node) const override {
        return node.available().fits(task.request());
    }
};

class GpuTypePredicatePlugin final : public PredicatePlugin {
public:
    bool fits(const Task& task, const Node& node) const override {
        return ResourcePredicatePlugin{}.fits(task, node) &&
               (task.gpu_type() == "generic" || task.gpu_type() == node.gpu_type());
    }
};
