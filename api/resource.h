#pragma once

// 一份资源，第一版只统计整张 GPU。
struct Resource {
    int gpu = 0;

    // 调度器筛选节点时，用可用资源检查申请量，不扣减 GPU。
    bool fits(const Resource& request) const {
        return request.gpu >= 0 && request.gpu <= gpu;
    }
};
