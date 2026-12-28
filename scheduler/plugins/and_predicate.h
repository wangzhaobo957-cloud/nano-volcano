#pragma once

#include "scheduler/plugins/predicate.h"
#include <initializer_list>
#include <vector>

// 组合多个过滤规则。只有所有子 Predicate 都通过，节点才是候选节点。
class AndPredicatePlugin final : public PredicatePlugin {
public:
    AndPredicatePlugin(std::initializer_list<const PredicatePlugin*> predicates)
        : predicates_(predicates) {}

    bool fits(const Task& task, const Node& node) const override {//判断节点是否符合任务的条件
        for (const PredicatePlugin* predicate : predicates_) {
            if (predicate == nullptr || !predicate->fits(task, node)) {
                return false;
            }
        }
        return true;
    }

private:
    std::vector<const PredicatePlugin*> predicates_;
};
