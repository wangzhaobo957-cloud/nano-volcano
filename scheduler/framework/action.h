#pragma once

#include "scheduler/framework/session.h"

// 一轮调度中的一个步骤。动作通过同一个 Session 传递状态。
class Action {//动作类
public:
    virtual ~Action() = default;
    virtual void execute(Session& session) const = 0;
};
