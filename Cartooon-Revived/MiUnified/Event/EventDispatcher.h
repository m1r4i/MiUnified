#pragma once
#include <vector>
#include <algorithm>
#include <mutex>
#include "Event.h"

class EventDispatcher {
public:
    void AddListener(EventVisitor* l) {
        std::scoped_lock lock(mtx_);
        if (dispatching_) {
            pending_add_.push_back(l);
        }
        else {
            listeners_.push_back(l);
        }
    }

    void RemoveListener(EventVisitor* l) {
        std::scoped_lock lock(mtx_);
        if (dispatching_) {
            pending_remove_.push_back(l);
        }
        else {
            auto new_end = std::remove(listeners_.begin(), listeners_.end(), l);
            listeners_.erase(new_end, listeners_.end());
        }
    }

    void Dispatch(Event& e) {
        std::vector<EventVisitor*> copy;
        {
            std::scoped_lock lock(mtx_);
            dispatching_ = true;
            copy = listeners_;  // 現在のリスナーをコピー
        }

        // コピー上で実行するので再確保の影響を受けない
        for (auto* l : copy) {
            if (l) {
                e.Accept(*l);
                if (e.handled) break;
            }
        }

        {
            std::scoped_lock lock(mtx_);
            dispatching_ = false;

            // 保留していた追加リスナーを反映
            for (auto* l : pending_add_) {
                listeners_.push_back(l);
            }
            pending_add_.clear();

            // 保留していた削除リスナーを反映
            for (auto* l : pending_remove_) {
                auto new_end = std::remove(listeners_.begin(), listeners_.end(), l);
                listeners_.erase(new_end, listeners_.end());
            }
            pending_remove_.clear();
        }
    }

private:
    std::vector<EventVisitor*> listeners_;
    std::vector<EventVisitor*> pending_add_;
    std::vector<EventVisitor*> pending_remove_;
    bool dispatching_ = false;
    mutable std::mutex mtx_;
};
