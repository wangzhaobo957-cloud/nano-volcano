#pragma once

#include "api/queue.h"

class QueueOrderPlugin {
public:
    virtual ~QueueOrderPlugin() = default;
    virtual int score(const Queue& queue) const = 0;
};

// 教学版队列排序。先照顾低于 guarantee 的队列，再用 weight 抵消已使用量。
class WeightedQueueOrderPlugin final : public QueueOrderPlugin {
public:
    int score(const Queue& queue) const override {
        const Resource& guarantee = queue.spec().guarantee;
        const Resource& used = queue.allocated();
        int deficit = 0;
        if (guarantee.gpu > used.gpu) ++deficit;
        if (guarantee.cpu > used.cpu) ++deficit;
        if (guarantee.memory > used.memory) ++deficit;

        const long long used_total = 1LL * used.gpu + used.cpu + used.memory;
        const long long weighted_used = used_total * 1000 / queue.spec().weight;
        return static_cast<int>(deficit * 1000000LL +
                                queue.spec().weight * 1000LL - weighted_used);
    }
};
