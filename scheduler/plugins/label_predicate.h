#pragma once

#include "scheduler/plugins/predicate.h"

class NodeLabelPredicatePlugin final : public PredicatePlugin {
public:
    NodeLabelPredicatePlugin(std::string key, std::string value)
        : key_(std::move(key)), value_(std::move(value)) {}

    bool fits(const Task&, const Node& node) const override {
        return node.has_label(key_, value_);
    }

private:
    std::string key_;
    std::string value_;
};
