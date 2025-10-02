#pragma once

#include "thread_pool.h"
#include <memory>
#include <mutex>
#include <chrono>
#include <future>

namespace meeting_ctrl {

// 线程池单例类
 
class ThreadPoolSingleton {
public:

    static bool init(size_t threads = std::thread::hardware_concurrency()) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (instance_) {
            return false;  
        }
        instance_ = std::make_unique<ThreadPool>(threads);
        return true;
    }

    static bool init(const ThreadPoolStruct& config) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (instance_) {
            return false;  
        }
        instance_ = std::make_unique<ThreadPool>(config);
        return true;
    }

    static ThreadPool& getInstance() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            instance_ = std::make_unique<ThreadPool>(std::thread::hardware_concurrency());
        }
        return *instance_;
    }

    static ThreadPool& getInstance(const ThreadPoolStruct& config) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            instance_ = std::make_unique<ThreadPool>(config);
        }
        return *instance_;
    }

    template<class F, class... Args>
    static auto enqueue(TaskPriority priority, F&& f, Args&&... args) 
        -> std::future<typename std::invoke_result<F, Args...>::type> {
        return getInstance().enqueue(priority, std::forward<F>(f), std::forward<Args>(args)...);
    }

    // 获取线程池统计信息
    static ThreadPool::Stats getStats() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return ThreadPool::Stats{};  // 返回空统计
        }
        return instance_->get_stats();
    }

    // 获取当前队列大小
    static size_t getQueueSize() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return 0;
        }
        return instance_->queue_size();
    }

    // 获取线程池大小
    static size_t getPoolSize() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return 0;
        }
        return instance_->size();
    }

    // 暂停线程池
    static bool pause() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return false;
        }
        instance_->pause();
        return true;
    }

    // 恢复线程池
    static bool resume() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return false;
        }
        instance_->resume();
        return true;
    }

    // 优雅关闭线程池
    static bool shutdown(std::chrono::milliseconds timeout = std::chrono::milliseconds::max()) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return true; // 已经是关闭状态
        }
        
        // 优雅关闭
        bool success = instance_->shutdown(timeout);
        if (success) {
            instance_.reset(); // 成功关闭后释放资源
        }
        return success;
    }

    // 立即销毁线程池实例
    static void destroy() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (instance_) {
            instance_->stop_now(); // 立即停止
            instance_.reset();     // 释放资源
        }
    }

    // 检查线程池是否存在
    static bool exists() {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<bool>(instance_);
    }

    // 获取线程池状态
    static ThreadPoolState getState() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!instance_) {
            return ThreadPoolState::STOPPED;
        }
        return instance_->get_state();
    }

    // 禁止拷贝和赋值 
    ThreadPoolSingleton(const ThreadPoolSingleton&) = delete;
    ThreadPoolSingleton& operator=(const ThreadPoolSingleton&) = delete;

private:
    ThreadPoolSingleton() = default;
    
    // 线程池实例
    static std::unique_ptr<ThreadPool> instance_;
    
    // 全局互斥锁
    static std::mutex mutex_;
};

} // namespace meeting_ctrl 