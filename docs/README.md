# Nano-Volcano 学习文档

Nano-Volcano 是一个使用 C++20 编写的 GPU 调度教学项目。它参考真实 Volcano 的核心概念，但先去掉 Kubernetes、Informer 和并发控制等工程复杂度，让调度生命周期可以在本地直接阅读和测试。

## 学习方式

每一课只引入一个新的核心概念，遵循下面的顺序：

1. 先提出一个调度问题。
2. 对照真实 Volcano 源码确认它在生产项目中的角色。
3. 在 Nano-Volcano 中实现一个更小的模型。
4. 使用测试验证数据和状态变化。
5. 回到整体架构，说明下一步为什么存在。

当前先沿着资源生命周期学习：

```text
Resource → Node → Task → Job → Cluster → First Fit Scheduler → PodGroup / Gang Scheduling
```

## 从一个测试读懂调度流程

打开 [workflow_test.cpp](../tests/workflow_test.cpp)，先看两次 `controller.sync_job("test-job")` 中间的 `scheduler.run_round()`。测试用内存 API 模拟 Pod，直接调用调谐函数。事件如何触发调谐可以单独看 [informer_work_queue_test.cpp](../tests/informer_work_queue_test.cpp)。

| 调用 | 发生了什么 | Task 数 | 空闲 GPU |
|---|---|---:|---:|
| 第一次 [sync_job](../controller/job_controller.h) | 创建 Pending 的 PodGroup | 0 | 6 |
| 第一轮 [run_round](../scheduler/scheduler.h) | [Enqueue](../scheduler/actions/enqueue.h) 允许整组入队，PodGroup 变为 InQueue | 0 | 6 |
| 第二次 sync_job | [activate_tasks](../api/job.h) 按 replicas 创建 Worker | 3 | 6 |
| 第二轮 run_round | [Allocate](../scheduler/actions/allocate.h) 为每个 Worker 选择节点，达到 minAvailable 后提交 | 3 | 0 |

最后看 [import_pod_status](../kubernetes/adapter.h)。绑定后的 Pod 已经有节点，状态仍是 Pending。模拟 Kubelet 上报 Running 后，任务继续占用 GPU。三个 Worker 都成功后，节点的 6 张卡全部归还，队列用量回到 0。

## 当前进度

| 课程 | 主题 | Nano-Volcano 代码 | 对应 Volcano 源码 | 状态 |
|---|---|---|---|---|
| 1 | 资源模型 | `api/resource.h` | `pkg/scheduler/api/resource_info.go` | 已完成 |
| 2 | 节点资源 | `api/node.h` | `pkg/scheduler/api/node_info.go` | 已完成 |
| 3 | 调度任务 | `api/task.h` | `pkg/scheduler/api/job_info.go` 中的 `TaskInfo` | 已完成 |
| 4 | Node 与 Task 关联 | `Node::allocate()` / `release()` | `NodeInfo.AddTask()` / `RemoveTask()` | 已完成 |
| 5 | 作业模型 | `api/job.h` | `staging/.../batch/v1alpha1/job.go` 中的 `JobSpec` / `TaskSpec` | 已完成 |
| 6 | 集群状态 | `store/cluster.h` | `pkg/scheduler/api/cluster_info.go` | 已完成 |
| 7 | 基础调度 | `scheduler/scheduler.h` | `pkg/scheduler/scheduler.go` | 已完成 |

## 第一阶段：资源模型

### 第 1 课：Resource

文件：`api/resource.h`、`tests/resource_test.cpp`

目标是回答“剩余资源能否满足一次申请”。当前只支持整张 GPU。`fits()` 只检查资源，不修改资源，资源分配由 Node 负责。

### 第 2 课：Node

文件：`api/node.h`、`tests/node_test.cpp`

Node 保存节点名称、GPU 总容量和按 Task ID 记录的分配关系。它不保存单独的 `available_` 字段，而是根据容量和分配记录计算剩余 GPU，避免多个字段互相不一致。

### 第 3 课：Task

文件：`api/task.h`、`tests/task_test.cpp`

Task 表示一个独立调度单元，对应一个具体 Worker。字段包括 `id`、`job_id`、`request`、`node_name` 和 `status`。新任务初始处于 `Pending`。

### 第 4 课：Node 与 Task 的关联

一次分配同时更新 Node 的分配记录和 Task 的节点名称、Bound 状态。真实 Volcano 的对应逻辑位于 `pkg/scheduler/api/node_info.go` 的 `NodeInfo.AddTask()` 和 `RemoveTask()`。

## 第二阶段：作业和集群

### 第 5 课：Job

文件：`api/job.h`、`tests/job_test.cpp`

Job 管理一组属于同一次训练的 Task。`replicas` 决定创建多少个 Task，`min_available` 描述最低需要多少个成员，`per_worker` 描述每个 Worker 的资源申请。当前版本只支持一种 Worker 角色。

真实 Volcano 的对应对象是 `JobSpec`、`TaskSpec`、`TaskSpec.Replicas` 和 `JobSpec.MinAvailable`。

### 第 6 课：Cluster

文件：`store/cluster.h`、`tests/cluster_test.cpp`

Cluster 统一管理节点和作业，并提供 `allocate(job_id, task_index, node_name)` 与 `release(job_id, task_index)`。Cluster 负责查找对象，资源检查和记账仍由 Node 负责。

真实 Volcano 的对应数据结构是 `pkg/scheduler/api/cluster_info.go` 中的 `ClusterInfo.Jobs` 和 `ClusterInfo.Nodes`。

## 第三阶段：最小调度器

### 第 7 课：First Fit

文件：`scheduler/scheduler.h`、`tests/scheduler_test.cpp`

`Scheduler::run_once()` 遍历 Job、Pending Task 和 Node，找到第一个资源足够的节点后调用 `Cluster::allocate()`。当前没有实现 Gang、Priority、Queue、Binpack、DRF、Preemption 或 Reclaim。

## 当前整体架构

```mermaid
flowchart TB
    C["Cluster"]
    C --> N["Nodes"]
    C --> J["Jobs"]
    N --> N1["Node"]
    N --> N2["Node"]
    J --> T1["Task"]
    J --> T2["Task"]
    S["First Fit Scheduler"] --> C
    S -->|"选择节点"| N
    S -->|"处理 Pending Task"| T1
    T1 -->|"Bound"| N1
    T2 -->|"Bound"| N2
```

## 当前一次调度的生命周期

```mermaid
sequenceDiagram
    participant U as 调用者
    participant C as Cluster
    participant S as Scheduler
    participant J as Job
    participant N as Node
    participant T as Task
    U->>C: submit_job(JobSpec)
    C->>J: 创建 Job
    J->>T: 根据 replicas 创建 Task
    U->>S: run_once()
    S->>C: 读取 Jobs 和 Nodes
    S->>J: 找到 Pending Task
    S->>N: 检查剩余 GPU
    S->>C: allocate(job, task, node)
    C->>N: allocate(task)
    N->>T: 设置 node_name 和 Bound
    N-->>S: 分配成功
```

## 下一阶段：为什么需要 PodGroup？

当前 First Fit 会逐个分配 Task。一个作业可能只成功分配部分 Task，作业无法运行，但已经占用的 GPU 还没有被撤销。

下一阶段将引入 `PodGroup`、`Statement`、`GangReady`、`Commit` 和 `Discard`。对应真实 Volcano 的源码是：

- `pkg/controllers/job/job_controller_actions.go`
- `pkg/scheduler/framework/statement.go`
- `pkg/scheduler/plugins/gang/gang.go`
- `pkg/scheduler/actions/allocate/allocate.go`

## 教学约定

遇到陌生函数时，先确认它属于哪个组件、输入是什么、修改了什么、谁会继续处理输出。第一遍暂时跳过 Kubernetes API 细节、Informer、WorkQueue、并发控制、日志指标、错误重试和代码生成文件。

每完成一个概念都用测试验证。当前构建只依赖本机 Clang 和 C++20，尚未引入 CMake 或第三方测试框架。

```bash
cd /Users/bilibili/test/nano-volcano
for src in tests/*.cpp; do
  clang++ -std=c++20 -Wall -Wextra -pedantic -I. "$src" -o /tmp/nano-volcano-test
  /tmp/nano-volcano-test
done
```

## 第 8 课：PodGroup 与最小 Gang Scheduling

文件：`api/pod_group.h`、`scheduler/scheduler.h` 中的 `run_once_gang()`、`tests/gang_test.cpp`

### First Fit 的反例

集群有 `node-a: 2 GPU` 和 `node-b: 1 GPU`。一个作业有两个 Task，每个 Task 申请 2 GPU，`min_available = 2`。

逐个调度可能得到：

```text
worker-0 → node-a
worker-1 → Pending
```

作业需要两个成员才能运行，但已经占用了 2 张 GPU。

### PodGroup

`PodGroup` 目前只保存 `job_id` 和 `min_member`，表达 Job 级别的最低成员要求。真实 Volcano 的对应概念是 `PodGroup.Spec.MinMember`。

### 当前 Gang 调度流程

`run_once_gang()` 先为 Pending Task 做临时分配，然后统计已经 Bound 的成员。达到 `PodGroup.min_member` 时保留本轮分配，否则逐个 `release`，恢复原状态。

当前使用 `Node::release()` 作为简化回滚机制。真实 Volcano 使用 `Statement` 暂存 Allocate 操作，并通过 `Commit()` 或 `Discard()` 处理提交和撤销。

当前测试证明资源不足时 Gang 调度不会留下部分 Bound Task，资源满足最低成员数时临时分配会保留，First Fit 与 Gang Scheduling 的结果可以直接对比。

对应真实 Volcano：

- `pkg/scheduler/plugins/gang/gang.go`
- `pkg/scheduler/api/job_info.go` 中的 `JobInfo.IsReady()`
- `pkg/scheduler/framework/statement.go`
- `pkg/scheduler/actions/allocate/allocate.go`

当前还没有实现 PodGroup 的 Kubernetes 状态、Enqueue 阶段和独立 Statement。下一步应先抽取 `Statement`，让调度器不再直接用 Node 的释放操作模拟事务。

## 第 9 课：Statement、Commit 和 Discard

文件：`scheduler/framework/statement.h`、`tests/statement_test.cpp`

上一课的 Gang 调度器直接把临时分配记录在一个 `vector` 中，再调用 `Cluster::release()` 回滚。本课把这段职责抽成 `Statement`。

### Statement 的职责

`Statement` 记录本轮调度尝试过的 `(job_id, task_index)`，并提供两个结束操作：

- `commit()`：保留已经做出的分配。
- `discard()`：逆序撤销本 Statement 的全部分配。

```text
Statement.allocate()
    ↓
Cluster.allocate()
    ↓
记录操作
    ↓
GangReady?
    ├── 是：Commit
    └── 否：Discard
```

逆序撤销是为了让操作之间存在依赖时更安全。当前一个操作只占用独立 GPU，因此顺序影响不大，但这个习惯与事务回滚一致。

### 与真实 Volcano 的对应关系

真实 Volcano 的 `pkg/scheduler/framework/statement.go` 也会暂存 Allocate、Pipeline 和 Evict 等操作。`Commit()` 将临时操作写入调度缓存，`Discard()` 放弃本轮操作。

Nano-Volcano 当前仍然会在 `Statement.allocate()` 中立即修改内存中的 Cluster，Statement 只负责记录和撤销。这是为了保持代码简单。真实版本的 Statement 和 Cache 会有更细的资源账本。

`Scheduler::run_once_gang()` 现在的主干是：

```text
创建 Statement
  ↓
尝试分配 Task
  ↓
GangReady
  ├── true  → statement.commit()
  └── false → statement.discard()
```

这样 Scheduler 已经不需要直接操作 `release()` 来表达失败回滚，事务语义集中在 Framework 层。

## 第 10 课：Enqueue 阶段

文件：`api/job.h`、`store/cluster.h`、`scheduler/scheduler.h`、`tests/enqueue_test.cpp`

Enqueue 是作业准入阶段。它回答“这个 Job 现在是否可以进入后续调度流程”，暂时不把任何 Task 绑定到节点。

Nano-Volcano 为 Job 增加了两个阶段：

```text
Pending → InQueue
```

`enqueue_once()` 使用最低成员所需的总 GPU 作为第一版准入条件：

```text
min_available × per_worker.gpu <= 集群总空闲 GPU
```

这只是教学用的简化策略。它只判断总量，不判断这些 GPU 能否放在具体节点上，因此通过 Enqueue 后仍可能在 Gang 阶段失败。

例如两个 Task 每个需要 2 GPU，集群有 `node-a: 3 GPU` 和 `node-b: 1 GPU`。总量足够 4 GPU，所以 Job 可以进入 `InQueue`，但只有一个节点能容纳 Task，Gang 调度仍会回滚。

当前生命周期变成：

```text
submit_job()
    ↓
Job = Pending
    ↓
enqueue_once()
    ↓
Job = InQueue
    ↓
run_once_gang()
    ↓
Statement + GangReady
```

真实 Volcano 的对应逻辑是 `pkg/scheduler/actions/enqueue/enqueue.go` 中的 `Action.Execute()`，以及 `ssn.JobEnqueueable(job)` 和 `PodGroupInqueue` 状态。真实系统中 Job Controller 会根据 PodGroup 是否已经入队决定是否继续创建 Pod。Nano-Volcano 当前仍在 Job 初始化时创建 Task，只用 Job Phase 模拟这道准入边界。

## 第 11 课：Cluster 持有 PodGroup

文件：`api/pod_group.h`、`store/cluster.h`、`scheduler/scheduler.h`、`tests/enqueue_test.cpp`

之前 `run_once_gang()` 每次遇到 Job 都临时构造一个 PodGroup。这样无法表达一个资源对象从创建到入队的连续状态，也无法让其他组件读取同一个 PodGroup。

现在 `Cluster` 同时保存三类资源：

```text
Cluster
├── Jobs
├── PodGroups
└── Nodes
```

`JobController::sync()` 创建一个同 ID 的 Pending PodGroup。`enqueue_once()` 更新这个 PodGroup 为 `InQueue`。`run_once_gang()` 读取 Cluster 中的 PodGroup，而不是重新构造临时对象。

调度状态的来源变成：

```text
Job        描述用户作业和 Task
PodGroup   描述成组调度要求及阶段
Node       记录 GPU 分配
```

这更接近真实 Volcano：Job Controller 创建 PodGroup，Scheduler 更新 PodGroup 状态，Controller 和 Scheduler 都通过资源对象协作。Nano-Volcano 仍然是单进程内存模型，没有 API Server 和 Informer。

## 第 12 课：拆出 JobController

文件：`controller/job_controller.h`、`tests/controller_test.cpp`

之前 `Cluster::submit_job()` 会同时保存 Job 和创建 PodGroup。现在把 PodGroup 创建移到 `JobController::sync()`。

当前流程变成：

```text
JobController.submit(spec)
    ↓
Cluster 保存 Job
    ↓
暂时没有 PodGroup
    ↓
JobController.sync()
    ↓
Cluster 创建 Pending PodGroup
```

`sync()` 可以重复执行而不会重复创建 PodGroup，这为后续模拟 Kubernetes Controller 的幂等调谐打下基础。

真实 Volcano 中对应的是 Job Controller 的事件处理和 `syncJob()`，其中 `createOrUpdatePodGroup()` 负责创建或更新 PodGroup。Nano-Volcano 当前仍然在 Job 构造时创建 Task，下一课再把 Task 激活从 Job 构造阶段拆到 PodGroup 入队之后。

## 第 13 课：PodGroup 入队后激活 Task

文件：`api/job.h`、`controller/job_controller.h`、`store/cluster.h`、`tests/controller_test.cpp`

这一步进一步拆开了作业生命周期。`Job` 构造时只保存 `JobSpec`，`tasks_` 为空。`JobController::sync()` 发现 PodGroup 已经是 `InQueue` 后，才调用 `Cluster::activate_job_tasks()` 创建 Worker Task。

```text
submit Job
    ↓
Job 存在，Task 还未激活
    ↓
Controller sync
    ↓
创建 Pending PodGroup
    ↓
Scheduler Enqueue
    ↓
PodGroup = InQueue
    ↓
Controller 再次 sync
    ↓
激活 replicas 个 Task
```

`activate_tasks()` 是幂等的，重复调谐不会创建第二组 Task。真实 Volcano 中，Job Controller 会根据 PodGroup 状态决定何时继续同步任务和创建 Pod。Nano-Volcano 还没有真实 Pod 对象，但已经把这条职责边界显式化。


<a id="session-round"></a>

## 第 14 课 · Session 如何组织一轮调度

先打开 [session_test.cpp](../tests/session_test.cpp)，再读 [Scheduler::run_round](../scheduler/scheduler.h) 和 [Session](../scheduler/framework/session.h)。

一次 run_round 创建一个 Session，先把它交给 enqueue，再交给 allocate_gang。两者共享集群引用，并将统计结果写入同一个 RoundResult。函数返回后统计重新起算，PodGroup 状态和已提交的绑定保留在 Cluster 中。一个 Session 可以处理多个 Job，每个需要试分配的 Job 单独使用一个 Statement。

```cpp
controller.submit({"train", 2, 2, {2}});
controller.sync();                    // 创建 Pending PodGroup
auto first = scheduler.run_round();   // 入队，尚无 Task
controller.sync();                    // 创建两个 Worker
auto second = scheduler.run_round();  // 尝试成组分配
```

实验从 3 卡和 1 卡两台机器开始。每个 Worker 必须在一台机器上获得 2 卡。

| 轮次 | 进入本轮前的变化 | 新入队 Job | 新绑定 Task | 回滚 Task | 剩余 GPU |
|---|---|---:|---:|---:|---:|
| 1 | train 已有 PodGroup | 1 | 0 | 0 | 4 |
| 2 | Controller 创建了两个 Worker | 0 | 0 | 1 | 4 |
| 3 | 新增 2 卡节点，另一个作业 other 提交并完成首次调谐 | 1 | 2 | 0 | 2 |
| 4 | 暂不调用 Controller | 0 | 0 | 0 | 2 |

第二轮试放一个 Worker 后，两台机器各剩 1 卡，另一个 Worker 无处可放。Statement 撤销试分配。第三轮 other 只完成入队，绑定的两个 Worker 都属于 train。第四轮表明 Scheduler 不会替 Controller 创建 Worker。

旧入口 run_once 仅用于 First Fit 对照。enqueue_once 和 run_once_gang 分别独立执行单阶段实验。完整轮次请使用 run_round。

对照 Volcano 的 pkg/scheduler/scheduler.go 中 Scheduler.runOnce，关注 OpenSession、action.Execute(ssn) 和 CloseSession。真实框架在 pkg/scheduler/framework/session.go 的 openSession 中调用 Snapshot。当前 C++ 模型直接访问单线程内存集群，没有快照隔离、插件注册或独立写回阶段。

## 第 15 课：Cluster Snapshot

文件：`scheduler/framework/snapshot.h`、`scheduler/framework/session.h`、`tests/snapshot_test.cpp`

之前 Session 只保存 `Cluster&`，调度过程中读取的是实时集群。现在 Session 创建时复制节点、Job 和 PodGroup，得到一个 `ClusterSnapshot`。

```text
Session 创建
    ↓
Snapshot(Cluster)
    ↓
Enqueue / Allocate 读取 Snapshot
    ↓
Statement 同步更新 Snapshot 和真实 Cluster
```

快照解决的是“本轮调度使用哪一份观察结果”。Session 创建后，外部新增节点不会改变它已经看到的节点集合。调度尝试成功时，Statement 同时在快照和真实 Cluster 中扣减资源，保证同一轮的后续 Job 不会重复选择已经被前一个 Job 占用的 GPU。Discard 时两边一起恢复。

当前实现仍然是内存拷贝，不是 Kubernetes 中的并发一致性协议。真实 Volcano 在 `pkg/scheduler/framework/session.go` 的 `openSession()` 中调用 `schedulerCache.Snapshot()`，然后在 Session 内进行调度计算，最后通过更新器和 Cache 写回状态。

## 第 18 课：引入 JobReady Plugin

文件：`scheduler/plugins/job_ready.h`、`scheduler/plugins/gang.h`、`tests/plugin_test.cpp`

之前 AllocateAction 直接调用 `PodGroup::ready()`，调度动作同时承担了流程和成组规则。现在将规则抽成 `JobReadyPlugin`。

`GangPlugin` 实现当前的默认规则，仍然是 `ready_members >= min_member`。Session 持有一个可选的 Plugin 指针，AllocateAction 只调用 `session.job_ready(...)`，不再直接依赖 Gang 的判断实现。

这对应真实 Volcano 的两步设计：Gang Plugin 在 `OnSessionOpen` 中通过 `AddJobReadyFn` 注册规则，Allocate 阶段通过 `ssn.JobReady(job)` 调用规则。Nano-Volcano 先用 C++ 虚函数和 Session 注入完成同样的依赖方向。

测试中的 `AlwaysReadyPlugin` 和 `NeverReadyPlugin` 证明 AllocateAction 可以替换 JobReady 规则，而不需要修改 Action 本身。第一版只抽出了 JobReady 规则，节点过滤和节点排序将在后续课程中继续插件化。


<a id="actions"></a>

## 第 16 课 · 把调度轮次拆成 Action

如果想在准入和分配之间检查作业状态，应该改哪一段算法？打开 [action_test.cpp](../tests/action_test.cpp)，看测试如何把观察动作插在中间。

```cpp
auto first = scheduler.run_round({enqueue, check, allocate});
```

1. [Scheduler::run_round](../scheduler/scheduler.h) 创建一次 Session，按列表顺序调用每个动作。默认列表只有 Enqueue 和 Allocate。
2. [Action](../scheduler/framework/action.h) 只约定 execute(Session&) 接口。引用让不同动作访问同一个 Session。
3. [EnqueueAction](../scheduler/actions/enqueue.h) 检查最低 GPU 需求。成功后 Session 将 PodGroup 的 InQueue 状态同步到集群和本轮快照。
4. 测试里的 CheckAdmission 已经看见 InQueue 和本轮新增的入队计数。此时 Worker 数量仍为零。
5. [AllocateAction](../scheduler/actions/allocate.h) 读取快照内已有的 Worker，沿用 First Fit 和 Gang 检查。Controller 随后创建的 Worker 需要等下一轮重新取快照才参与分配。

本轮动作自己产生的变化应当对后续动作可见。集群在快照创建后独立发生的变化要等下一轮读取。Statement 只能撤销自己成功预留的资源，重复分配失败不能删除已有绑定。

对照 Volcano 的 pkg/scheduler/framework/interface.go 中 Action 和 pkg/scheduler/scheduler.go 中 runOnce。第一遍只读 Execute(ssn) 调用。Nano-Volcano 暂时通过 C++ 列表组合动作，尚未引入配置加载和插件注册。


<a id="commit"></a>

## 第 17 课 · 试排成功后，为什么还要重新校验？

从 [提交冲突实验](../tests/commit_conflict_test.cpp) 开始。节点 a 和 b 各有 2 卡，train 的两个 Worker 各要 2 卡。试排时都能放下，提交前 other 用掉了 b。

| 时刻 | 快照空闲卡数 | Cluster 空闲卡数 |
|---|---:|---:|
| 创建 Session | 4 | 4 |
| train 完成两次试排 | 0 | 4 |
| other 在真实集群占用 b | 0 | 2 |
| train 提交失败，撤销本次操作 | 4 | 2 |
| 创建下一轮 Session | 2 | 2 |

沿着 [Statement](../scheduler/framework/statement.h) 的三个方法阅读。

1. `allocate()` 只改工作快照，记录 Job ID、Task 下标和目标节点。此时 Cluster 中的 Task 仍是 Pending。
2. `discard()` 释放自己的快照预留。未关闭的 Statement 在离开作用域时也会自动执行这一步。
3. `commit()` 逐项调用 Cluster::allocate 重新检查任务状态与目标节点余量。a 成功、b 失败时，只撤销已经写入的 a，再丢弃两条快照预留。other 的绑定保留。成功时返回提交数，冲突时返回 0。

回滚恢复到试排前的快照，外部变化等下一轮刷新。[AllocateAction](../scheduler/actions/allocate.h) 将因冲突撤销的预留计入 rolled_back_tasks。这里按预留次数统计，同一个 Task 在不同尝试中可以被重复计数。

第 15 课中的分配双写从本课起改为延迟提交。Enqueue 仍同步更新两边的 PodGroup 阶段。实验用单线程顺序调用模拟冲突，不提供多线程原子性。对照 Volcano 的 pkg/scheduler/framework/statement.go，重点看 Allocate、Commit 和 Discard。真实 Volcano 提交分配还要通过 AddBindTask 进入异步绑定流程。

## 第 19 课：Predicate Plugin

文件：`scheduler/plugins/predicate.h`、`tests/predicate_test.cpp`

AllocateAction 之前直接调用 `node.available().fits(task.request())`。现在节点是否适合 Task 由 PredicatePlugin 判断。

默认实现 `GpuTypePredicatePlugin` 同时检查 GPU 数量和 GPU 型号。Task 的 `gpu_type` 为 `generic` 时表示不限制型号，指定 `A100` 或 `H100` 时只能选择同型号节点。

Node 现在保存 `gpu_type`，Task 也保存自己的 GPU 型号需求。Session 提供 `predicate_fits(task, node)`，AllocateAction 只通过 Session 查询过滤结果。

真实 Volcano 中对应的是 predicates 插件注册的过滤逻辑。Nano-Volcano 当前通过 C++ 接口注入单个 PredicatePlugin，下一步会将多个过滤规则组合起来，并抽出 NodeOrder Plugin 负责节点评分。

## 第 20 课：NodeOrder Plugin

文件：`scheduler/plugins/node_order.h`、`scheduler/framework/session.h`、`scheduler/actions/allocate.h`、`tests/node_order_test.cpp`

这一课把“节点能不能接收 Task”和“多个可用节点应该选哪一个”分成两个问题。

`PredicatePlugin` 负责过滤。它回答的是“这个节点是否满足 GPU 数量和 GPU 型号要求”。过滤失败的节点不会进入后续选择。

`NodeOrderPlugin` 负责排序。它的 `score(task, node)` 返回一个整数，分数越高，节点优先级越高。`AllocateAction` 会遍历所有通过 Predicate 的节点，记录最高分节点，再把 Task 的试分配交给 `Statement`。

默认的 `FirstFitNodeOrderPlugin` 对所有节点返回 0。分数相同的情况下，代码保留第一次遇到的节点。由于 `Cluster` 使用按名称排序的 `std::map` 保存节点，这仍然表现为确定的 First Fit。

测试中的 `PreferNamedNode` 给 GPU 型号为 `preferred` 的节点返回 100，普通节点返回 0。两个节点都能满足 4 卡 Task 时，最终选择 `b`，说明排序策略已经影响了实际绑定结果。

```text
Task
  ↓
PredicatePlugin
  ├── 不满足 → 排除节点
  └── 满足 → NodeOrderPlugin.score
                    ↓
              选择最高分节点
                    ↓
              Statement 试分配
```

真实 Volcano 中可以沿着 `pkg/scheduler/actions/allocate/allocate.go` 查看节点过滤和节点选择流程，再对照 `pkg/scheduler/framework/session_plugins.go` 中的插件注册方式。不同版本的 Volcano 会把节点打分实现放在 nodeorder 相关插件中，阅读时应以当前源码中的注册和调用关系为准。

Nano-Volcano 当前只注入一个 NodeOrder 插件，也只返回整数分数。真实 Volcano 还会组合多个插件、处理优先级和资源类型，并把结果用于更完整的调度决策。这里保留最小接口，是为了先看清 Predicate 与排序的职责边界。

## 第 21 课：Binpack NodeOrder Plugin

文件：`scheduler/plugins/binpack.h`、`tests/binpack_test.cpp`

First Fit 只关心遍历顺序。GPU 节点选择策略还可以主动把任务集中到已经较满的节点上，这就是 Binpack 的基本思想。

`BinpackNodeOrderPlugin::score()` 计算任务放置后的剩余 GPU，并返回它的相反数。剩余 GPU 越少，分数越高，因此更满的节点优先级更高。Predicate 已经先保证节点资源足够，所以评分阶段只比较合法候选节点。

测试中 `large` 有 8 张空闲 GPU，`small` 有 4 张空闲 GPU。一个任务申请 2 张 GPU：放到 `large` 后剩余 6 张，放到 `small` 后剩余 2 张。Binpack 选择 `small`，把大节点完整保留下来。

```text
候选节点
  ├── large: 8 - 2 = 6，score = -6
  └── small: 4 - 2 = 2，score = -2
                         ↓
                 选择分数更高的 small
```

真实 Volcano 的节点排序由调度框架调用 nodeorder 相关插件完成。阅读真实源码时，可以从 `pkg/scheduler/actions/allocate/allocate.go` 的节点选择流程进入，再追踪具体插件如何计算节点分数。Nano-Volcano 只保留“过滤后评分、选择最高分”这条主线，暂不处理 CPU、内存、拓扑和多插件分数合并。

## 第 22 课：Spread NodeOrder Plugin

文件：`scheduler/plugins/spread.h`、`tests/spread_test.cpp`

Binpack 会把任务尽量集中到较满的节点。Spread 采用相反的目标，优先选择放置后剩余 GPU 更多的节点，让任务分散到集群中。

`SpreadNodeOrderPlugin::score()` 返回任务放置后的剩余 GPU 数量。分数越高，说明节点放置后越空闲，因此优先级越高。它仍然依赖 Predicate 先过滤资源不足或 GPU 型号不匹配的节点。

同样使用 `large` 的 8 张 GPU 和 `small` 的 4 张 GPU，任务申请 2 张 GPU：

| 节点 | 放置后剩余 GPU | Spread 分数 |
|---|---:|---:|
| large | 6 | 6 |
| small | 2 | 2 |

所以 Spread 选择 `large`。在多个任务连续调度时，这种策略会尽量保留已经较满的节点之外的空间，形成更分散的布局。

Binpack 和 Spread 的差异可以概括为：

```text
Binpack：放置后剩余资源越少，分数越高
Spread ：放置后剩余资源越多，分数越高
```

真实 Volcano 中，节点排序策略由 nodeorder 相关插件参与调度决策。Nano-Volcano 将两种策略直接实现为 `NodeOrderPlugin`，便于在同一套 AllocateAction、Predicate 和 Statement 流程中替换算法。当前实验只比较 GPU 数量，尚未加入真实集群中的 CPU、内存、拓扑和多资源加权。

## 第 23 课：GPU 碎片对比实验

文件：`tests/fragmentation_test.cpp`

这一课把 Binpack 和 Spread 放进同一个完整调度场景。集群有三台各 8 卡的节点，依次提交 4 卡、4 卡、4 卡和 6 卡任务。

Binpack 会先集中放置三个 4 卡任务，最后仍有一台 8 卡节点可以容纳 6 卡任务，因此四个任务全部绑定。Spread 会把三个 4 卡任务分散到三台节点，每台只剩 4 卡，最后的 6 卡任务没有单个节点可以容纳，只能保持 Pending。

这个实验的重要观察是：Spread 失败时集群仍有 12 张空闲 GPU，失败原因是资源被切成了三个 4 卡碎片。调度器判断大任务能否运行时，需要检查单节点可用资源，而不能只看集群总量。

```text
Binpack：
8/8/8 → 4/8/8 → 0/8/8 → 0/4/8 → 0/4/2
                                      6 卡任务成功

Spread：
8/8/8 → 4/8/8 → 4/4/8 → 4/4/4
                                      6 卡任务等待
```

测试通过 `Session`、`EnqueueAction`、`AllocateAction`、`PredicatePlugin` 和两种 `NodeOrderPlugin` 运行完整路径。Nano-Volcano 仍然是单线程内存模型，真实 Volcano 还要处理多个调度轮次、任务状态变化、抢占和其他资源维度。

## 第 24 课：组合多个 Predicate

文件：`scheduler/plugins/and_predicate.h`、`tests/and_predicate_test.cpp`

一个节点通常需要同时满足多条规则。比如 GPU 型号必须是 H100，同时可用 GPU 至少达到某个门槛。把这些规则全部写进一个大型 Predicate 会让规则难以替换，因此增加 `AndPredicatePlugin` 负责组合多个已有 Predicate。

它的逻辑很简单：依次调用每个子 Predicate，任何一个失败就排除节点，全部通过才进入 NodeOrder 阶段。

测试中有三个节点：

| 节点 | GPU 型号 | 容量 | 结果 |
|---|---|---:|---|
| small-h100 | H100 | 2 | 容量规则失败 |
| large-a100 | A100 | 8 | 型号规则失败 |
| large-h100 | H100 | 8 | 两条规则都通过 |

任务申请 2 张 GPU，最终只能选择 `large-h100`。

```text
Task
  ↓
GpuTypePredicate ─┐
                  ├── AndPredicate ── 通过 ──> NodeOrder
CapacityPredicate ┘
                  └── 任一失败 ──────> 排除
```

真实 Volcano 的 Predicate 通常由框架注册并在节点过滤阶段共同参与。Nano-Volcano 这里使用 C++ 组合对象表达同样的依赖关系，仍然没有引入 Kubernetes 标签、CPU 和内存字段。

## 第 25 课：Node Label Predicate

文件：`api/node.h`、`store/cluster.h`、`scheduler/plugins/label_predicate.h`、`tests/label_predicate_test.cpp`

GPU 型号只能表达硬件差异。实际集群还需要用标签描述节点池、可用区域或租户专属资源池。现在 `Node` 保存一个字符串键值标签表，`Cluster::add_node()` 可以在创建节点时写入标签。

`NodeLabelPredicatePlugin` 接收一个键和值，只允许标签完全匹配的节点通过。它可以和 GPU 型号 Predicate 通过 `AndPredicatePlugin` 组合，形成“型号正确并且属于 training 池”的过滤条件。

```cpp
cluster.add_node("training", {8}, "H100", {{"pool", "training"}});
NodeLabelPredicatePlugin pool("pool", "training");
```

真实 Volcano 会从 Kubernetes Node 对象的 labels、annotations 和资源信息构造调度器中的 NodeInfo。Nano-Volcano 只保存最小的字符串标签，并采用精确键值匹配，暂不支持标签表达式、拓扑层级或动态更新。

## 第 26 课：阶段 7 多资源调度

文件：`api/resource.h`、`api/node.h`、`api/task.h`、`api/job.h`、`scheduler/plugins/predicate.h`、`scheduler/plugins/node_order.h`、`tests/multiresource_test.cpp`

前面的课程只统计 GPU。阶段 7 把资源模型扩展为 GPU、CPU 和内存三个维度，并让同一条调度链路同时检查它们。

### 资源模型

`Resource` 现在保存三个整数资源量。`Resource::fits()` 只有在申请量非负，并且三个维度都不超过可用量时才返回 true。`Node::available()` 会从容量中扣除每个已分配 Task 的 GPU、CPU 和内存。

```cpp
Resource node_capacity{8, 32, 64};
Resource task_request{2, 8, 16};
node_capacity.fits(task_request); // true
```

`Cluster::available_resource()` 和 `ClusterSnapshot::available_resource()` 汇总三种资源。`EnqueueAction` 也使用三种资源计算 PodGroup 的最低成员需求，因此准入阶段不会只看 GPU 总量。

### 节点过滤

新增 `ResourcePredicatePlugin`，负责检查节点当前剩余资源是否满足 Task 请求。`GpuTypePredicatePlugin` 先调用它，再检查 GPU 型号。节点 GPU 足够、CPU 不足的情况会在 Predicate 阶段被排除。

### 多资源节点评分

不同资源的单位不能直接相加。8 张 GPU、32 个 CPU 和 64 GiB 内存的数值含义不同，所以本课先把任务实际申请的每个维度转换为“放置后剩余量占节点容量的比例”，再将比例相加。

```text
每个维度的剩余比例 × 1000
            ↓
      三个维度相加
            ↓
Binpack 取负数，Spread 保持正数
```

容量为 0 的维度不参与评分，这保证了之前 GPU-only 节点仍然可以使用。Binpack 选择综合剩余比例较低的节点，Spread 选择综合剩余比例较高的节点。

测试覆盖三个层次：

1. `Resource::fits()` 同时拒绝 GPU、CPU 或内存不足。
2. `ResourcePredicatePlugin` 排除 GPU 足够但 CPU 不足的节点。
3. 相同任务分别使用 Binpack 和 Spread，验证多资源比例会改变最终节点选择。

真实 Volcano 的对应源码包括 `pkg/scheduler/api/resource_info.go` 中的 `Resource`、`Add`、`Sub` 和 `LessEqual`，`pkg/scheduler/api/node_info.go` 中的 `Allocatable`、`Used`、`Idle`，以及 `pkg/scheduler/plugins/predicates/predicates.go` 和 `pkg/scheduler/plugins/nodeorder/nodeorder.go`。真实实现使用 Kubernetes resource.Quantity 和更多资源类型，Nano-Volcano 使用整数模型来突出资源流转和插件边界。

## 第 27 课：阶段 8 多队列与多租户

文件：`api/queue.h`、`api/job.h`、`store/cluster.h`、`scheduler/framework/snapshot.h`、`scheduler/plugins/queue_order.h`、`scheduler/actions/allocate.h`、`tests/queue_test.cpp`

阶段 7 解决了一个 Job 如何使用多种资源。阶段 8 解决多个团队如何共享同一个集群。Job 现在带有 `queue` 字段，Cluster 保存多个 Queue，Queue 记录自己的资源使用量和策略参数。

### Queue 的四个核心字段

```cpp
struct QueueSpec {
    std::string id;
    Resource guarantee;
    Resource capability;
    int weight;
};
```

- `guarantee` 表示队列希望优先获得的资源底线
- `capability` 表示队列的硬资源上限
- `weight` 参与队列排序，权重更高的队列在相同使用量下优先级更高
- `allocated` 由 Queue 根据成功绑定的 Task 自动记账

本课约定 capability 中为 0 的维度表示该维度没有硬上限。Cluster 启动时自动创建 `default` 队列，因此前面没有填写 queue 的 Job 可以继续运行。

### 分配和释放的记账路径

```text
Statement 试分配
    ↓
ClusterSnapshot.allocate
    ├── 检查 Queue capability
    ├── 扣减 Node 资源
    └── 增加 Queue allocated

Statement.commit
    ↓
Cluster.allocate
    ├── 再次检查 Queue capability
    ├── 写入真实 Node
    └── 写入真实 Queue
```

释放时反向执行。这样 Queue 的使用量和 Node 的分配记录保持一致，Statement discard 也会同时撤销快照中的 Queue 使用量。

### 队列排序

新增 `WeightedQueueOrderPlugin`。它先提高低于 guarantee 的队列分数，再根据 `weight` 抵消已使用量。`AllocateAction` 在处理 Job 前，按照所属 Queue 的分数排序 Job。

测试场景包含两个队列：

1. `team-a` capability 为 2 张 GPU，提交第二个 2 卡 Job 后，第二个 Job 保持 Pending。
2. `high` 的 weight 为 2，`low` 的 weight 为 1，唯一节点只有 4 张 GPU。两个 Job 同时等待时，`high` 先获得节点。

真实 Volcano 的对应源码包括 `pkg/scheduler/api/queue_info.go`、`pkg/scheduler/plugins/proportion/proportion.go` 和 `pkg/scheduler/plugins/drf/drf.go`。真实 Proportion 插件还会计算 real capability、guarantee 和队列之间的资源比例，DRF 会按多资源的主导份额进行公平排序。Nano-Volcano 当前用一个 C++ `WeightedQueueOrderPlugin` 表达队列优先级，保留了资源上限、保证和权重的依赖方向。

当前实现仍有两个教学边界。`guarantee` 负责排序优先级，尚未实现独立的资源预留。Queue 排序使用 GPU、CPU 和内存使用量的简单加权，尚未实现真实 Volcano 的 DRF 主导资源份额算法。

## 第 28 课：阶段 9 抢占与资源回收

文件：`api/job.h`、`api/queue.h`、`scheduler/actions/preempt.h`、`scheduler/actions/reclaim.h`、`scheduler/framework/session.h`、`tests/preemption_test.cpp`

阶段 8 只能让 Queue 记录上限和使用量。某个低优先级 Job 占满节点后，新的高优先级 Job 仍然没有资源可用。阶段 9 增加两个释放资源的动作。

### Priority Preempt

`JobSpec` 增加 `priority` 和 `preemptible`。

```cpp
JobSpec high{
    "high", 1, 1, {4}, "default", 10, true
};
```

`PreemptAction` 的流程是：

1. 找到已入队、仍有 Pending Task 的 Job
2. 检查当前节点是否有符合 Predicate 的资源
3. 如果没有，寻找优先级更低且 `preemptible=true` 的 Bound Task
4. 按最低优先级优先释放受害者
5. 让后续 AllocateAction 重新绑定高优先级 Task

为了让高优先级 Job 有机会触发抢占，`EnqueueAction` 允许 `priority > 0` 的 Job 在集群总容量可以满足时先入队，即使当前空闲资源暂时不足。普通 priority 为 0 的 Job 仍然使用当前空闲资源准入规则。

### Queue Reclaim

`ReclaimAction` 处理另一种原因。目标 Queue 低于自己的 guarantee，而其他 Queue 使用量已经高于自己的 guarantee 时，ReclaimAction 可以释放其他 Queue 中优先级不高于目标 Job 的可抢占 Task。

```text
protected Queue allocated < guarantee
              ↓
borrower Queue allocated > guarantee
              ↓
ReclaimAction 释放 borrower Task
              ↓
AllocateAction 绑定 protected Job
```

两种动作的区别是：Preempt 以 Job priority 为主要依据，Reclaim 以 Queue guarantee 为主要依据。两者都通过 `Session::release_task()` 同时更新真实 Cluster 和 Session Snapshot，Queue 的 allocated 记账也会同步减少。

默认 Scheduler 轮次现在是：

```text
Enqueue → Reclaim → Preempt → Allocate
```

真实 Volcano 中可以对照 `pkg/scheduler/actions/preempt`、`pkg/scheduler/actions/reclaim`、`pkg/scheduler/plugins/priority` 以及 Queue 的 Proportion 逻辑。真实实现还会处理 victim 选择策略、Pod 删除、异步绑定、PDB、任务状态和调度事件。Nano-Volcano 当前只释放 Bound Task，并在单线程内存模型中立即完成释放。

## 第 29 课：阶段 10 任务运行状态与资源释放

文件：`api/task.h`、`api/node.h`、`api/job.h`、`store/cluster.h`、`scheduler/framework/session.h`、`tests/lifecycle_test.cpp`

调度器把 Task 绑定到节点后，Task 还没有真正运行。阶段 10 把调度结果和运行结果分开，补上下面这条状态链：

```text
Pending → Bound → Running → Succeeded
                         └→ Failed
```

### Node 负责状态和资源的一致变化

- `Node::allocate()` 只接受 `Pending`，成功后变成 `Bound`，并写入 allocations
- `Node::start()` 只接受 `Bound`，变成 `Running`，资源继续保留
- `Node::finish()` 只接受 `Running` 和 `Succeeded` 或 `Failed`，删除 allocations，清空节点归属

所以 Task 进入 Running 后不会提前释放 GPU。只有任务成功或失败，Node 才把资源归还给节点。

`Cluster::start_task()`、`Cluster::finish_task()` 和 `ClusterSnapshot` 中对应方法同时维护 Queue 的 allocated 记账。`Session` 再把真实 Cluster 和本轮 Snapshot 的状态变化放在同一个调用中。

```text
Bound
  ↓ start_task
Running，Node 资源仍被占用
  ↓ finish_task(Succeeded/Failed)
终态，Node 和 Queue 资源释放
```

### Job 状态是 Task 状态的汇总

`Job::status()` 当前是一个派生值：

- 没有 Task 或所有 Task 仍在 Pending，Job 为 Pending
- 存在 Bound 或 Running Task，Job 为 Running
- 所有 Task 成功，Job 为 Succeeded
- 任意 Task 失败，Job 为 Failed

这使我们可以从单个 Task 的生命周期观察整个 Job 何时完成，而不需要额外复制一份状态。

真实 Volcano 中对应的是 `pkg/scheduler/api/types.go` 的 `TaskStatus`，其中还包含 Allocated、Pipelined、Binding、Releasing 和 Unknown 等生产状态。`pkg/scheduler/api/job_info.go` 的 `UpdateTaskStatus()` 会移动 `TaskStatusIndex` 中的 Task，并同步 Job 的资源统计。Kubernetes Pod 进入 Running、Succeeded 或 Failed 后，Scheduler Cache 的事件处理会更新对应 Task。Nano-Volcano 省略 API Server、Pod 事件和中间绑定状态，保留最核心的状态转换和资源释放因果关系。

## 第 30 课：阶段 11 生命周期回放与调度事件

文件：`api/event.h`、`store/event_log.h`、`store/cluster.h`、`scheduler/scheduler.h`、`tests/event_replay_test.cpp`

状态已经能够变化后，还需要知道每次变化何时发生、属于哪个调度轮次以及为什么发生。现在 Cluster 保存一个有序 `EventLog`，每个事件包含序号、轮次、事件类型、Job、Task、Node、Queue 和原因。

### 事件只记录真实状态边界

以下操作会写入事件：

- Job 提交
- PodGroup 创建
- Task 激活
- Job 入队
- 真实绑定提交
- Task 进入 Running
- Task 成功或失败
- Task 被释放、抢占或回收
- 资源释放
- 调度轮次开始和结束

`Statement` 在 ClusterSnapshot 中的试分配不会记录 `TaskBound`。只有 `Statement.commit()` 调用真实 `Cluster::allocate()` 成功后，才会产生绑定事件。这样回放结果不会把失败的试排当成真实状态。

### 回放查询

`EventLog::events_for_job()` 和 `events_for_task()` 返回保持全局序号的事件列表。一个 Task 的成功路径现在可以回放为：

```text
TaskActivated
    ↓
TaskBound
    ↓
TaskRunning
    ↓
TaskSucceeded
    ↓
ResourceReleased
```

抢占和回收分别记录 `TaskPreempted` 与 `TaskReclaimed`，原因字段会说明是低优先级受害者或 Queue guarantee 回收。

真实 Volcano 的状态来源包括 `pkg/scheduler/api/types.go` 的 TaskStatus、`pkg/scheduler/api/job_info.go` 的 `UpdateTaskStatus()`，以及 `pkg/scheduler/cache/event_handlers.go` 对 Kubernetes Pod 事件的处理。Nano-Volcano 当前用内存中的有序日志替代 Kubernetes Event、Informer 和指标系统，先建立完整因果链。下一步可以把 EventLog 接到可视化输出，再进入 Kubernetes API 接入。

## 第 31 课：阶段 12 集群状态与事件可视化

文件：`visualizer/state_view.h`、`tests/visualization_test.cpp`

现在可以直接把当前集群和历史事件转换成可读文本。这个视图只读 `Cluster` 和 `EventLog`，不会触发调度、修改 Task 或改变资源。

### 集群状态摘要

`visualizer::cluster_summary()` 按固定顺序输出三部分：

```text
Queues
Nodes
Jobs
```

Queue 部分展示 guarantee、capability、allocated 和 weight。Node 部分展示 GPU 型号、capacity 和 available。Job 部分展示 Queue、priority、Job 状态以及每个 Task 的状态、节点和资源请求。

Task 完成后节点归属为空，视图使用 `node=-` 表示资源已经释放。这样可以同时看到终态和资源回收结果。

### 事件时间线

`visualizer::event_timeline()` 输出 EventLog 的全局序号、调度轮次、事件类型和上下文：

```text
#7 round=2 TaskBound job=train task=train-worker-0 node=node-a queue=default
#8 round=3 TaskRunning job=train task=train-worker-0 node=node-a queue=default
#9 round=3 TaskSucceeded job=train task=train-worker-0 node=node-a queue=default
#10 round=3 ResourceReleased job=train task=train-worker-0 node=node-a queue=default reason=task finished
```

因为事件携带轮次和全局序号，调度决策、任务状态和资源释放可以放到同一条时间线上。抢占和回收事件也会展示原因字段。

真实 Volcano 没有对应的单一 `StateView` 类。可以从 `pkg/scheduler/api/node_info.go`、`pkg/scheduler/api/job_info.go`、`pkg/scheduler/framework/session.go` 和 `pkg/scheduler/cache/event_handlers.go` 组合出同样的观察信息。生产环境通常通过日志、Metrics、Kubernetes Event 和调试接口暴露这些数据。Nano-Volcano 当前输出纯文本，暂未引入 Web 服务、JSON 序列化或持久化事件存储。

## 第 32 课：阶段 13 Kubernetes 资源适配第一步

文件：`kubernetes/resources.h`、`kubernetes/in_memory_api.h`、`kubernetes/adapter.h`、`tests/kubernetes_adapter_test.cpp`

真实 Kubernetes 接入不能让调度算法直接操作 API Server。第一步先建立资源边界和同步方向。

### Kubernetes 风格资源

`kubernetes/resources.h` 定义了最小资源对象：

- `QueueResource`
- `NodeResource`
- `JobResource`
- `PodGroupResource`
- `PodResource`

这些对象只包含 API 层需要的字段。调度器内部仍使用 `Job`、`Task`、`Node`、`PodGroup` 和 `Queue`。

### API Server 模拟

`InMemoryKubeApi` 模拟 API Server 的资源存储，提供创建、查询、更新 Pod 状态和资源列表能力。它的作用是先固定 Adapter 依赖的方向，后续可以替换为 Kubernetes C++ 客户端或 HTTP 客户端。

### Adapter 的两条同步方向

```text
InMemoryKubeApi
    ├── import_resources()
    │       ↓
    │   Cluster
    │
    ├── export_controller_state()
    │       ↑
    │   PodGroup / Pod
    │
    └── import_pod_status()
            ↓
        Task Running / Succeeded / Failed
```

导入阶段把 Node、Queue 和 Job 复制到 Cluster。`JobController` 仍负责创建 PodGroup，Scheduler 仍负责 Enqueue 和 Allocate。导出阶段把 Cluster 中的 PodGroup 和 Task 投影成 PodGroupResource、PodResource。Task 为 Bound 时，Pod 仍是 Pending，但已经带有 `node_name`，这对应 Kubernetes Pod 已被绑定、等待 Kubelet 启动的阶段。

外部把 Pod 更新为 Running、Succeeded 或 Failed 后，`import_pod_status()` 才回写 Cluster。Running 更新要求 API Pod 的 nodeName 和 Task 当前绑定节点一致，避免错误 Pod 状态推进错误 Task。

完整测试路径是：

```text
API Job / Node
    ↓ import_resources
Cluster
    ↓ JobController
PodGroup
    ↓ Scheduler
Bound Task
    ↓ export_controller_state
API Pod(nodeName=node-a)
    ↓ update_pod_status
Running / Succeeded
    ↓ import_pod_status
Cluster Task 和资源状态
```

真实 Volcano 的阅读入口是 `pkg/controllers/job/job_controller.go`、`pkg/controllers/job/job_controller_handler.go`、`pkg/scheduler/cache/cache.go`、`pkg/scheduler/scheduler.go`，以及 `staging/src/volcano.sh/apis/pkg/apis/batch/v1alpha1` 中的 Job 和 PodGroup API 定义。真实系统使用 Informer、WorkQueue 和 Kubernetes API Server，Nano-Volcano 当前使用同步调用和内存 API，暂未实现网络、版本号、Informer、WorkQueue 和并发冲突处理。

## 第 33 课：阶段 13 Informer、WorkQueue 和 Worker

文件：`kubernetes/informer.h`、`kubernetes/work_queue.h`、`kubernetes/controller_worker.h`、`controller/job_controller.h`、`tests/informer_work_queue_test.cpp`

上一课的 Adapter 需要调用方主动同步。现在加入事件驱动的最小模型。

### FakeInformer

`FakeInformer<Resource>` 保存一份本地缓存，并提供三类回调：

```text
add(key, object)
update(key, object)
remove(key)
```

回调接收资源 key 和对象内容。key 使用 Kubernetes 常见的 `namespace/name` 形式，Worker 处理时取最后一个 `/` 后的名称。

### WorkQueue 的去重语义

同一个资源可能快速产生多次更新。`WorkQueue` 使用 key 去重：

```text
Add(train)       → [train]
Update(train)    → [train]
Worker Get       → processing(train)
Worker Done      → 移除 train
```

如果 Worker 处理期间又收到同一个 key，WorkQueue 会在 `done()` 后再次排队。这保留了 Kubernetes workqueue 的 dirty/processing 核心语义，避免重复执行同一 key，同时不会丢掉处理期间到达的最新变化。

### 两种 Worker

`JobControllerWorker` 从 Job WorkQueue 取 key，调用 `JobController::sync_job()`。这个方法只调谐一个 Job，并保持创建 PodGroup 和激活 Task 的幂等性。

`PodStatusWorker` 从 Pod WorkQueue 取 key，调用 Adapter 的单 Pod 状态同步。Pod 进入 Running 时，必须和 Task 当前绑定的 nodeName 一致，才会推进 Task。Succeeded 或 Failed 会完成 Task 并释放资源。

```text
Job Informer
    ↓ add/update
Job WorkQueue
    ↓ get
JobControllerWorker
    ↓
sync_job

Pod Informer
    ↓ update
Pod WorkQueue
    ↓ get
PodStatusWorker
    ↓
import_pod_status
```

真实 Volcano 中可以对照 `pkg/controllers/job/job_controller.go`、`pkg/controllers/job/job_controller_handler.go` 中的 Informer 回调和调谐入口，`pkg/scheduler/cache/event_handlers.go` 中的 Pod/Node 事件处理，以及 Controller 使用的 workqueue worker。Nano-Volcano 当前没有 goroutine、限速重试、ResourceVersion 冲突和 delete tombstone，FakeInformer 与 WorkQueue 只用于先固定事件到调谐的依赖方向。
