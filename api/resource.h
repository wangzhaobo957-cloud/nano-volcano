#pragma once

// 一份节点或任务资源。CPU、内存和 GPU 使用教学模型中的整数单位。
struct Resource {//gpu,cpu,memory变量
    int gpu = 0;
    int cpu = 0;
    int memory = 0;

    bool non_negative() const {//检查资源是否为负
        return gpu >= 0 && cpu >= 0 && memory >= 0;
    }

    // 调度器筛选节点时，同时检查所有资源，不修改当前对象。
    bool fits(const Resource& request) const {
        return request.non_negative() && request.gpu <= gpu &&
               request.cpu <= cpu && request.memory <= memory;
    }
};
