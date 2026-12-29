#pragma once

#include <cstddef>
#include <string>
#include <vector>

enum class EventType {
    RoundStarted,
    RoundFinished,
    JobSubmitted,
    PodGroupCreated,
    TaskActivated,
    JobEnqueued,
    TaskBound,
    TaskRunning,
    TaskSucceeded,
    TaskFailed,
    TaskReleased,
    TaskPreempted,
    TaskReclaimed,
    ResourceReleased
};

inline const char* event_type_name(EventType type) {
    switch (type) {
    case EventType::RoundStarted: return "RoundStarted";
    case EventType::RoundFinished: return "RoundFinished";
    case EventType::JobSubmitted: return "JobSubmitted";
    case EventType::PodGroupCreated: return "PodGroupCreated";
    case EventType::TaskActivated: return "TaskActivated";
    case EventType::JobEnqueued: return "JobEnqueued";
    case EventType::TaskBound: return "TaskBound";
    case EventType::TaskRunning: return "TaskRunning";
    case EventType::TaskSucceeded: return "TaskSucceeded";
    case EventType::TaskFailed: return "TaskFailed";
    case EventType::TaskReleased: return "TaskReleased";
    case EventType::TaskPreempted: return "TaskPreempted";
    case EventType::TaskReclaimed: return "TaskReclaimed";
    case EventType::ResourceReleased: return "ResourceReleased";
    }
    return "Unknown";
}

struct Event {
    std::size_t sequence = 0;
    std::size_t round = 0;
    EventType type = EventType::RoundStarted;
    std::string job_id;
    std::string task_id;
    std::string node_name;
    std::string queue_id;
    std::string reason;
};
