#pragma once

#include <deque>
#include <set>
#include <string>

namespace kubernetes {

// 最小 WorkQueue。相同 key 在等待期间只保留一份，处理期间再次到达会在 done 后重新排队。
class WorkQueue {
public:
    void add(const std::string& key) {//添加key到队列
        if (key.empty()) return;//如果key为空，直接返回
        const bool first_dirty = dirty_.insert(key).second;
        if (processing_.find(key) != processing_.end()) return;
        if (first_dirty) {
            queue_.push_back(key);
            queued_.insert(key);
        }
    }

    bool get(std::string& key) {
        if (queue_.empty()) return false;
        key = queue_.front();
        queue_.pop_front();
        queued_.erase(key);
        dirty_.erase(key);
        processing_.insert(key);
        return true;
    }

    void done(const std::string& key) {
        processing_.erase(key);
        if (dirty_.find(key) != dirty_.end() && queued_.insert(key).second) {
            queue_.push_back(key);
        }
    }

    bool empty() const { return queue_.empty(); }
    std::size_t size() const { return queue_.size(); }
    bool processing(const std::string& key) const {
        return processing_.find(key) != processing_.end();
    }

private:
    std::deque<std::string> queue_;//工作队列
    std::set<std::string> queued_;//已排队的key
    std::set<std::string> dirty_;//脏key
    std::set<std::string> processing_;//正在处理的key
};

inline std::string resource_name_from_key(const std::string& key) {
    const std::size_t slash = key.rfind('/');
    return slash == std::string::npos ? key : key.substr(slash + 1);
}

} // namespace kubernetes
