#pragma once

#include "api/job.h"
#include "api/pod_group.h"

class JobReadyPlugin {
public:
    virtual ~JobReadyPlugin() = default;
    virtual bool ready(const Job& job, const PodGroup& group,
                       int ready_members) const = 0;
};
