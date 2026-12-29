#pragma once

#include "api/event.h"
#include <utility>

class EventLog {
public:
    void append(Event event) {
        event.sequence = events_.size() + 1;
        events_.push_back(std::move(event));
    }

    const std::vector<Event>& events() const { return events_; }

    std::vector<Event> events_for_job(const std::string& job_id) const {
        std::vector<Event> result;
        for (const Event& event : events_) {
            if (event.job_id == job_id) result.push_back(event);
        }
        return result;
    }

    std::vector<Event> events_for_task(const std::string& task_id) const {
        std::vector<Event> result;
        for (const Event& event : events_) {
            if (event.task_id == task_id) result.push_back(event);
        }
        return result;
    }

private:
    std::vector<Event> events_;
};
