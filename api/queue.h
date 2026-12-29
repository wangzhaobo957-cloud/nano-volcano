#pragma once

#include "resource.h"
#include <stdexcept>
#include <string>
#include <utility>

// Queue 是共享集群资源的租户边界。
// capability 中为 0 的维度表示该维度不设置硬上限，便于保留 default 队列。
struct QueueSpec {
    std::string id;
    Resource guarantee{};//队列的资源保证
    Resource capability{};//队列的资源上限
    int weight = 1;//队列的权重
};

class Queue {
public:
    explicit Queue(const QueueSpec& spec) : spec_(spec) {
        if (spec_.id.empty() || spec_.weight <= 0 ||
            !spec_.guarantee.non_negative() || !spec_.capability.non_negative()) {
            throw std::invalid_argument("Queue ID 不能为空，资源和权重必须有效");
        }
    }

    const QueueSpec& spec() const { return spec_; }
    const Resource& allocated() const { return allocated_; }

    bool below_guarantee() const {
        return allocated_.gpu < spec_.guarantee.gpu ||
               allocated_.cpu < spec_.guarantee.cpu ||
               allocated_.memory < spec_.guarantee.memory;
    }

    bool above_guarantee() const {
        return allocated_.gpu > spec_.guarantee.gpu ||
               allocated_.cpu > spec_.guarantee.cpu ||
               allocated_.memory > spec_.guarantee.memory;
    }

    bool can_allocate(const Resource& request) const {//检查队列是否可以分配资源
        if (!request.non_negative()) return false;
        const Resource next = add(allocated_, request);
        return within_capability(next);
    }

    bool allocate(const Resource& request) {
        if (!can_allocate(request)) return false;
        allocated_ = add(allocated_, request);
        return true;
    }

    bool can_release(const Resource& request) const {
        return request.non_negative() && request.gpu <= allocated_.gpu &&
               request.cpu <= allocated_.cpu && request.memory <= allocated_.memory;
    }

    bool release(const Resource& request) {
        if (!can_release(request)) return false;
        allocated_.gpu -= request.gpu;
        allocated_.cpu -= request.cpu;
        allocated_.memory -= request.memory;
        return true;
    }

private:
    static Resource add(const Resource& left, const Resource& right) {
        return Resource{left.gpu + right.gpu,
                        left.cpu + right.cpu,
                        left.memory + right.memory};
    }

    bool within_capability(const Resource& value) const {
        const Resource& limit = spec_.capability;
        return (limit.gpu == 0 || value.gpu <= limit.gpu) &&
               (limit.cpu == 0 || value.cpu <= limit.cpu) &&
               (limit.memory == 0 || value.memory <= limit.memory);
    }

    QueueSpec spec_;//队列的规格
    Resource allocated_;//队列已分配的资源
};
