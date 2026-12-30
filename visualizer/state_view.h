#pragma once

#include "store/cluster.h"
#include "store/event_log.h"
#include <sstream>
#include <string>

namespace visualizer {

inline const char* task_status_name(TaskStatus status) {
    switch (status) {
    case TaskStatus::Pending: return "Pending";
    case TaskStatus::Bound: return "Bound";
    case TaskStatus::Running: return "Running";
    case TaskStatus::Succeeded: return "Succeeded";
    case TaskStatus::Failed: return "Failed";
    }
    return "Unknown";
}

inline const char* job_status_name(JobStatus status) {
    switch (status) {
    case JobStatus::Pending: return "Pending";
    case JobStatus::Running: return "Running";
    case JobStatus::Succeeded: return "Succeeded";
    case JobStatus::Failed: return "Failed";
    }
    return "Unknown";
}

inline void append_resource(std::ostringstream& output, const Resource& resource) {
    output << "gpu=" << resource.gpu
           << " cpu=" << resource.cpu
           << " memory=" << resource.memory;
}

inline std::string resource_text(const Resource& resource) {
    std::ostringstream output;
    append_resource(output, resource);
    return output.str();
}

inline std::string cluster_summary(const Cluster& cluster) {
    std::ostringstream output;
    output << "Queues\n";
    for (const auto& [queue_id, queue] : cluster.queues()) {
        output << "- " << queue_id
               << " guarantee(" << resource_text(queue.spec().guarantee) << ")"
               << " capability(";
        if (queue.spec().capability.gpu == 0 && queue.spec().capability.cpu == 0 &&
            queue.spec().capability.memory == 0) {
            output << "unlimited";
        } else {
            output << resource_text(queue.spec().capability);
        }
        output << ") allocated(" << resource_text(queue.allocated()) << ")"
               << " weight=" << queue.spec().weight << '\n';
    }

    output << "Nodes\n";
    for (const auto& [node_name, node] : cluster.nodes()) {
        output << "- " << node_name
               << " gpu_type=" << node.gpu_type()
               << " capacity(" << resource_text(node.capacity()) << ")"
               << " available(" << resource_text(node.available()) << ")\n";
    }

    output << "Jobs\n";
    for (const auto& [job_id, job] : cluster.jobs()) {
        output << "- " << job_id
               << " queue=" << job.spec().queue
               << " priority=" << job.spec().priority
               << " status=" << job_status_name(job.status())
               << " tasks=" << job.tasks().size() << '\n';
        for (const Task& task : job.tasks()) {
            output << "  - " << task.id()
                   << " status=" << task_status_name(task.status())
                   << " node=" << (task.node_name().empty() ? "-" : task.node_name())
                   << " request(" << resource_text(task.request()) << ")\n";
        }
    }
    return output.str();
}

inline std::string event_timeline(const EventLog& log) {
    std::ostringstream output;
    for (const Event& event : log.events()) {
        output << "#" << event.sequence
               << " round=" << event.round
               << " " << event_type_name(event.type);
        if (!event.job_id.empty()) output << " job=" << event.job_id;
        if (!event.task_id.empty()) output << " task=" << event.task_id;
        if (!event.node_name.empty()) output << " node=" << event.node_name;
        if (!event.queue_id.empty()) output << " queue=" << event.queue_id;
        if (!event.reason.empty()) output << " reason=" << event.reason;
        output << '\n';
    }
    return output.str();
}

} // namespace visualizer
