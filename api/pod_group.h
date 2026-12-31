#pragma once

#include <stdexcept>
#include <utility>
#include <string>

enum class PodGroupPhase { Pending, InQueue };

// PodGroup 表达一组 Task 的最低调度要求和调度阶段。podgroup属于一个job作业。

//来理解一下job ,task ,podgroup 的关系
//job 是一个作业，一个作业可以有多个任务
//podgroup 是一个podgroup，一个podgroup属于一个Job
//task是一个任务，属于一个job作业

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
    PodGroupPhase phase() const { return phase_; }
    void mark_in_queue() { phase_ = PodGroupPhase::InQueue; }

    bool ready(int member_count) const {
        return member_count >= min_member_;
    }

private:
    std::string job_id_;//PodGroup所属的Job ID，这里标注了podgroup属于一个job作业
    int min_member_;//PodGroup的最低成员数，这里标注了podgroup的最低成员数
    PodGroupPhase phase_ = PodGroupPhase::Pending;//PodGroup的调度阶段
};
