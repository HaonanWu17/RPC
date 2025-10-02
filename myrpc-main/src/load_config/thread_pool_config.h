#pragma once

#include <string>
#include <cstdint>
#include <nlohmann/json.hpp>

namespace rpc {

    class ThreadPoolConfig {
    public:
        ThreadPoolConfig() = default;
        ~ThreadPoolConfig() = default;
        ThreadPoolConfig(const ThreadPoolConfig&) = delete;
        ThreadPoolConfig& operator=(const ThreadPoolConfig&) = delete;
        ThreadPoolConfig(ThreadPoolConfig &&) = delete;
        ThreadPoolConfig& operator=(ThreadPoolConfig &&) = delete;

        void SetMaxThreads(uint16_t max_threads) { max_threads_ = max_threads; }
        uint16_t GetMaxThreads() const { return max_threads_; }

        void SetCoreThreads(uint16_t core_threads) { core_threads_ = core_threads; }
        uint16_t GetCoreThreads() const { return core_threads_; }

        void SetQueueSize(uint32_t queue_size) { queue_size_ = queue_size; }
        uint32_t GetQueueSize() const { return queue_size_; }

        void SetKeepAliveTime(uint32_t keep_alive_time) { keep_alive_time_ = keep_alive_time; }
        uint32_t GetKeepAliveTime() const { return keep_alive_time_; }

        bool InitThreadPoolConfig(const nlohmann::json& config);
        
    private:
        uint16_t max_threads_ = 0;         //最大线程数
        uint16_t core_threads_ = 0;        //核心线程数
        uint32_t queue_size_ = 0;          //任务队列大小
        uint32_t keep_alive_time_ = 0;     //空闲线程存活时间
    };

} //namespace rpc