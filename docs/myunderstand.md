volcano创建了多种资源对象来满足他的调度需求
包括Job、Task、Node、Cluster，resource
job包含多个task
node包含多个resource
cluster包含多个node和job
podgroup绑定一个Job，一个Job可以有多个task



第九课
说人话就是创建了statement对象, 用于保存一轮调度中已经尝试的分配，这样让schedule可以根据这个对象来判断是否满足gangang条件

第十课
enqueue
解答了job是否允许进入后续资源调度流程。
cluster包含job包含task
这里值得注意的点是目前enqueue是一个scheduler的方法，而不是别的。


q:问题，这里写一个enqueue方法有什么用？看不懂啊，那我直接跑一次run_once_gang方法不就行了？这个enqueue不就是做了一层准入控制？
工程上为什么这么写？
看了下解释，是因为多一层状态，让有资格被调度的job进入队列，阻挡大部分不能调度的job，只有当podgroup的状态变为inqueue的时候才会进行调度
Enqueue 的价值在于把“合法作业”转化为“当前允许进入调度流程的作业”，并通过状态变化控制后续 Pod 创建，提供动态准入、背压和资源管理边界。




第十一课
cluster持有podgroup，现在cluster同时持有node,job,podgroup三种对象，job创建的时候,podgroup也会同步进行创建
submit_job()
    ↓
创建 Job 和 PodGroup
    ↓
PodGroup = Pending
    ↓
enqueue_once()
    ↓
PodGroup = InQueue
    ↓
run_once_gang()
    ↓
Statement + GangReady

第十二课
拆出jobcontroller
job_controller里面有调谐，有submit作业。
现在cluster里面绑定了Node和job,podgroup



14
引入session,随着功能不断增加，调度步骤之间需要上下文的通信，所以需要session对象来保证一轮调度的协同工作


15引入snapshot
原有session里面写的是引用cluster，所以在一次调度的过程中他的状态会发生变化，导致观察的状态不稳定。
现在statement里面会同时更新2份状态，一份是snapshot,一份是cluster


16
将action进行抽离，进行解耦
因为原来入队列，申请资源都是调度器的一个    action，目前都写在schedule里面，但是如果以后我们想要实现新的action那么，schedule就会越来越
臃肿，不便查看

引入快照的好处是可以在不创建pod资源的前提下，进行一次预演，还有一个问题是，就算快照可以成功申请，但是实际执行的时候还可能会出现资源不足，
我们需要在真正提交的时候再进行一次检查，确认资源是否足够，类似于db的乐观锁机制。






到现在为止，我们在调度器目录下创建了action,framework，plugins几个目录，我想问下这几个目录的名称该如何理解
framework组织一轮调度该怎么运行，运行骨架
RoundResult run_round() {
    return run_round({enqueue_, allocate_});
}
调度动作action，这一轮执行哪些步骤，

调度插件plugin,每个步骤采用什么判断和算法
