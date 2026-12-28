#pragma once

#include "scheduler/plugins/job_ready.h"

class GangPlugin final : public JobReadyPlugin {
public:
    bool ready(const Job&, const PodGroup& group,
               int ready_members) const override {
        return group.ready(ready_members);
    }
};
