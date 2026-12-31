# Nano-Volcano 教学路线

## 项目目标

通过逐步实现一个可运行的 C++20 GPU 调度器，理解真实 Volcano 的核心设计、演化原因和源码结构。

Nano-Volcano 会保留 Volcano 的主要调度概念，先省略 Kubernetes API Server、Informer、WorkQueue 和复杂并发控制。每一步都保持代码可编译、可测试、可阅读。

## 教学方法

每一课按照下面的顺序进行：

1. 提出一个真实调度问题。
2. 对照 Volcano 源码确认对应角色。
3. 在 Nano-Volcano 中实现最小版本。
4. 编写测试验证状态和资源变化。
5. 更新项目文档。
6. 回到完整生命周期，说明下一步为什么存在。

第一遍优先理解组件职责和资源流转，工程细节会在主流程稳定后再补充。

## 总体阶段

```mermaid
flowchart TB
    A["第一阶段\n资源模型"]
    B["第二阶段\n最小调度器"]
    C["第三阶段\nPodGroup 和 Gang"]
    D["第四阶段\nJob Controller"]
    E["第五阶段\nScheduler Framework"]
    F["第六阶段\nGPU 调度策略"]
    G["第七阶段\n多资源调度"]
    H["第八阶段\n多租户资源管理"]
    I["第九阶段\n抢占和回收"]
    J["第十阶段\n任务运行和状态反馈"]
    K["第十一阶段\n可视化"]
    L["第十二阶段\n接入 Kubernetes"]

    A --> B --> C --> D --> E --> F --> G --> H --> I --> J --> K --> L
```

## 第一阶段：建立资源模型

目标是回答集群中有什么资源，以及任务需要什么资源。

| 课程 | 内容 | Nano-Volcano | Volcano 对照 |
|---|---|---|---|
| 1 | Resource | `api/resource.h` | `pkg/scheduler/api/resource_info.go` |
| 2 | Node | `api/node.h` | `pkg/scheduler/api/node_info.go` |
| 3 | Task | `api/task.h` | `pkg/scheduler/api/job_info.go` 中的 `TaskInfo` |
| 4 | Node 与 Task 关联 | `Node::allocate()`、`release()` | `NodeInfo.AddTask()`、`RemoveTask()` |
| 5 | Job | `api/job.h` | `JobSpec`、`TaskSpec` |
| 6 | Cluster | `store/cluster.h` | `ClusterInfo` |

完成后建立下面的关系：

```text
Cluster
├── Node
│   └── Task 分配记录
├── Job
│   └── Task
└── PodGroup
```

## 第二阶段：实现最小调度器

目标是让程序自动选择节点。

| 课程 | 内容 |
|---|---|
| 7 | First Fit |
| 8 | 调度轮次 |
| 9 | Pending Task 过滤 |
| 10 | 资源不足和下一轮调度 |

流程如下：

```text
遍历 Job
    ↓
找到 Pending Task
    ↓
遍历 Node
    ↓
找到第一个资源足够的节点
    ↓
调用 Cluster::allocate()
```

这一版是后续算法的基线，用来暴露逐个调度的问题。

## 第三阶段：实现成组调度

目标是理解为什么普通 First Fit 不够，以及 Gang Scheduling 如何解决问题。

| 课程 | 内容 | Nano-Volcano | Volcano 对照 |
|---|---|---|---|
| 11 | PodGroup | `api/pod_group.h` | `PodGroup.Spec.MinMember` |
| 12 | PodGroup 持久化 | `Cluster::pod_groups_` | API Server 中的 PodGroup |
| 13 | Enqueue | `Scheduler::enqueue_once()` | `actions/enqueue/enqueue.go` |
| 14 | GangReady | `PodGroup::ready()` | `JobInfo.IsReady()`、Gang Plugin |
| 15 | Statement | `scheduler/framework/statement.h` | `framework/statement.go` |
| 16 | Commit / Discard | `Statement::commit()`、`discard()` | `Statement.Commit()`、`Discard()` |
| 17 | Gang 调度 | `run_once_gang()` | `actions/allocate` 与 Gang Plugin |

目标流程：

```text
Job 提交
    ↓
创建 PodGroup
    ↓
PodGroup Pending
    ↓
Enqueue
    ↓
PodGroup InQueue
    ↓
尝试分配多个 Task
    ↓
GangReady
    ├── 满足 → Commit
    └── 不满足 → Discard
```

## 第四阶段：拆分 Job Controller

目标是让 Nano-Volcano 的生命周期更接近真实 Volcano。

早期模型在提交时创建全部对象。现在已经分开提交、创建 PodGroup 和激活 Task。

| 课程 | 内容 |
|---|---|
| 18 | Job Controller 对象 |
| 19 | Job 提交和初始化 |
| 20 | 创建 PodGroup |
| 21 | PodGroup 状态变化 |
| 22 | 根据 InQueue 创建 Task |
| 23 | Job 状态更新 |
| 24 | Controller 完整生命周期 |

目标流程：

```text
submit Job
    ↓
Job Controller 创建 PodGroup
    ↓
Scheduler Enqueue
    ↓
Job Controller 创建 Task
    ↓
Scheduler Allocate
```

## 第五阶段：实现 Scheduler Framework

目标是理解真实 Volcano 为什么需要 Session、Action 和 Plugin。

| 课程 | 内容 | Volcano 对照 |
|---|---|---|
| 25 | Session | `framework/session.go` |
| 26 | Cluster Snapshot | `SchedulerCache.Snapshot()` |
| 27 | Action 接口 | `actions/*` |
| 28 | Enqueue Action | `actions/enqueue` |
| 29 | Allocate Action | `actions/allocate` |
| 30 | Plugin 接口 | `framework/framework.go` |
| 31 | 调度轮次框架 | `scheduler.go` |

最终结构：

```cpp
Session session = scheduler.open_session();
enqueue.execute(session);
allocate.execute(session);
backfill.execute(session);
scheduler.close_session(session);
```

## 第六阶段：实现 GPU 节点选择策略

目标是理解 GPU 调度中的节点过滤和节点排序。

| 课程 | 内容 |
|---|---|
| 32 | Node Predicate |
| 33 | First Fit |
| 34 | Best Fit |
| 35 | Binpack |
| 36 | Spread |
| 37 | GPU 碎片实验 |
| 38 | 不同策略对比 |

重点实验是使用多个 8 卡节点，先提交多个 2 卡任务，再提交一个 8 卡任务，对比 Binpack 和 Spread 对 GPU 碎片的影响。

这一阶段已经完成：

- GPU 型号
- A100 和 H100 匹配
- 节点标签
- GPU、CPU、内存联合判断

## 第七阶段：实现多资源调度

目标是让一个 Task 同时申请 GPU、CPU 和内存，并让 Predicate、Enqueue 和 NodeOrder 共同使用多资源模型。

| 课程 | 内容 | Nano-Volcano | Volcano 对照 |
|---|---|---|---|
| 39 | Resource 扩展 | `api/resource.h` | `pkg/scheduler/api/resource_info.go` |
| 40 | Node 多资源余量 | `Node::available()` | `pkg/scheduler/api/node_info.go` |
| 41 | 多资源 Predicate | `ResourcePredicatePlugin` | `pkg/scheduler/plugins/predicates` |
| 42 | 多资源 Binpack | `BinpackNodeOrderPlugin` | `pkg/scheduler/plugins/nodeorder` |
| 43 | 多资源 Spread | `SpreadNodeOrderPlugin` | `pkg/scheduler/plugins/nodeorder` |
| 44 | 多资源碎片实验 | `tests/multiresource_test.cpp` | Predicate 与 NodeOrder 组合 |

阶段 7 已完成。Nano-Volcano 当前使用整数资源和归一化剩余比例，真实 Volcano 使用 Kubernetes resource.Quantity 并支持更多资源类型。

## 第八阶段：实现多队列和多租户

目标是理解多个团队如何共享 GPU 集群。

| 课程 | 内容 | Volcano 对照 |
|---|---|---|
| 45 | Queue | `api/queue.h`、`QueueInfo` |
| 46 | Queue Guarantee | `QueueSpec::guarantee` |
| 47 | Queue Capability | `QueueSpec::capability` |
| 48 | Queue Weight | `QueueSpec::weight` |
| 49 | Queue Order | `WeightedQueueOrderPlugin` |
| 50 | Queue 资源记账 | `Cluster`、`ClusterSnapshot` |
| 51 | 多队列实验 | `tests/queue_test.cpp` |

重点观察一个队列空闲时其他队列是否可以借用资源，以及多个队列同时有任务时如何分配。

## 第九阶段：实现 Reclaim 和 Preemption

目标是理解资源借用和高优先级任务抢占。

| 课程 | 内容 | Volcano 对照 |
|---|---|---|
| 52 | Job Priority | `JobSpec::priority` |
| 53 | Victim 选择 | `PreemptAction` |
| 54 | Reclaim | `ReclaimAction` |
| 55 | 可抢占和不可抢占任务 | `JobSpec::preemptible` |
| 56 | Gang 作业抢占 | 后续扩展 |
| 57 | 抢占和回收实验 | `tests/preemption_test.cpp` |

## 第十阶段：实现任务运行和状态反馈

目标是补齐从调度成功到作业完成的生命周期。

| 课程 | 内容 |
|---|---|
| 58 | Task Bound |
| 59 | Task Running |
| 60 | Task Succeeded |
| 61 | Task Failed |
| 62 | Job Running |
| 63 | Job Completed |
| 64 | Job Failed |
| 65 | 资源释放 |
| 66 | 完整生命周期回放 |

阶段 10 已完成 `Bound → Running → Succeeded/Failed`、Job 状态汇总和终态资源释放。阶段 11 已完成有序 EventLog、Job/Task 查询、调度轮次事件以及抢占和回收事件。下一步是把 EventLog 接到可视化输出。

最终流程：

```text
Job Pending → PodGroup InQueue → Task Bound → Task Running
    → Task Succeeded → Job Completed → 释放 GPU
```

## 第十一阶段：可视化调度过程

目标是把调度决策展示出来。

计划增加：

- 集群节点视图
- Job 列表
- PodGroup 状态
- 调度事件
- 单步执行
- 算法切换
- 回滚展示
- 资源释放展示

阶段 11 已完成 `EventLog` 和生命周期事件。阶段 12 已完成纯文本集群状态摘要与事件时间线，下一步可以增加 JSON 输出和单步回放接口。

## 第十三阶段：接入真实 Kubernetes

最后再接入 Kubernetes，理解 Nano-Volcano 和生产级 Volcano 的工程差异。

| 课程 | 内容 |
|---|---|
| 67 | Kubernetes API Client |
| 68 | CRD |
| 69 | PodGroup 资源 |
| 70 | Informer |
| 71 | WorkQueue |
| 72 | Controller Worker |
| 73 | Scheduler Cache |
| 74 | Binding API |
| 75 | SchedulerName |
| 76 | 本地 Kubernetes 集群运行 |

阶段 13 已完成 Kubernetes 资源适配，以及 Informer、WorkQueue、JobControllerWorker 和 PodStatusWorker 的最小模型。当前事件可以通过 key 去重后驱动单个资源调谐。下一步实现 SchedulerCache。

最终架构：

```text
API Server
    ↓
Job Controller
    ↓
PodGroup / Pod
    ↓
Scheduler Cache
    ↓
Scheduler
    ↓
Bind Pod
    ↓
Kubelet
```

## 当前进度

已经完成：

```text
Resource
Node
Task
Job
Cluster
First Fit
PodGroup
Enqueue
Gang Scheduling
Statement
Commit / Discard
```

已完成 JobController、Session、快照与 Action 拆分。学习文档第 16 课对应本路线第 27～29 项。第 17 课补充快照试排与提交冲突。已完成 JobReady、Predicate、NodeOrder、Binpack、Spread、GPU 碎片对比实验、Predicate 组合、节点标签过滤、阶段 7 多资源调度、阶段 8 多队列与多租户、阶段 9 的 Priority Preempt 和 Queue Reclaim、阶段 10 的 Task 生命周期和资源释放、阶段 11 的生命周期回放与调度事件、阶段 12 的集群状态摘要和事件时间线，以及阶段 13 的 Kubernetes 风格资源适配、Informer 和 WorkQueue。下一步实现 SchedulerCache。

## 当前设计中的教学简化

以下内容是有意做出的简化，后续会逐步补齐：

1. 当前使用整数资源量，不管理具体 GPU UUID、Kubernetes resource.Quantity 或设备拓扑。
2. GPU、CPU 和内存已经加入最小多资源模型，GPU 拓扑信息仍未实现。
3. 当前调度对象和 Kubernetes 风格 API 对象全部保存在进程内存中。
4. 当前没有真实 API Server、Informer 和 WorkQueue，`InMemoryKubeApi` 只用于固定适配层接口。
5. Session 复制集群快照，准入阶段同步更新两份 PodGroup 状态。
6. Statement 在快照试排，提交时逐项校验，失败后撤销本次已写入的绑定。
7. 当前没有并发调度和多 Scheduler 协调。

这些简化服务于学习顺序，不代表真实 Volcano 的完整实现。
