#pragma once

#include <functional>
#include <map>
#include <string>

namespace kubernetes {

// 进程内 Informer，用来模拟 API Server Watch 事件和本地缓存。
template <typename Resource>
class FakeInformer {
public:
    using AddHandler = std::function<void(const std::string&, const Resource&)>;
    using UpdateHandler = std::function<void(const std::string&, const Resource&, const Resource&)>;
    using DeleteHandler = std::function<void(const std::string&, const Resource&)>;

    void set_add_handler(AddHandler handler) { on_add_ = std::move(handler); }
    void set_update_handler(UpdateHandler handler) { on_update_ = std::move(handler); }
    void set_delete_handler(DeleteHandler handler) { on_delete_ = std::move(handler); }

    void add(const std::string& key, const Resource& resource) {
        if (key.empty()) return;
        cache_[key] = resource;
        if (on_add_) on_add_(key, resource);
    }

    bool update(const std::string& key, const Resource& resource) {
        auto it = cache_.find(key);
        if (it == cache_.end()) {
            add(key, resource);
            return false;
        }
        Resource old = it->second;
        it->second = resource;
        if (on_update_) on_update_(key, old, resource);
        return true;
    }

    bool remove(const std::string& key) {
        auto it = cache_.find(key);
        if (it == cache_.end()) return false;
        Resource old = it->second;
        cache_.erase(it);
        if (on_delete_) on_delete_(key, old);
        return true;
    }

    const Resource* get(const std::string& key) const {
        auto it = cache_.find(key);
        return it == cache_.end() ? nullptr : &it->second;
    }

    std::size_t size() const { return cache_.size(); }

private:
    std::map<std::string, Resource> cache_;
    AddHandler on_add_;
    UpdateHandler on_update_;
    DeleteHandler on_delete_;
};

} // namespace kubernetes
