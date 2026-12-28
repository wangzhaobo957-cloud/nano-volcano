#pragma once
#include "api/node.h"
#include "api/task.h"
class NodeOrderPlugin {
public:
    virtual ~NodeOrderPlugin() = default;
    virtual int score(const Task&, const Node&) const = 0;
};
class FirstFitNodeOrderPlugin final : public NodeOrderPlugin {
public:
    int score(const Task&, const Node&) const override { return 0; }
};
