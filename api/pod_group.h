#pragma once

#include <stdexcept>
#include <utility>
#include <string>

// PodGroup 表达一组 Task 的最低调度要求。
// 第一版只保存 Job 级别的最小成员数。
class PodGroup 
{
public:
    PodGroup(std::string job_id, int min_member)
        : job_id_(std::move(job_id)), min_member_(min_member) {
        if (job_id_.empty() || min_member_ <= 0) {
            throw std::invalid_argument("PodGroup 的 Job ID 不能为空，最低成员数必须为正");
        }
    }

    const std::string& job_id() const { return job_id_; }
    int min_member() const { return min_member_; }

    bool ready(int member_count) const {
        return member_count >= min_member_;
    }

private:
    std::string job_id_;//PodGroup所属的Job ID
    int min_member_;//PodGroup的最低成员数
};
