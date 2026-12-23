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
























