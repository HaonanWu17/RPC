#include "thread_pool.h"
#include <iostream>
#include <sstream>

namespace meeting_ctrl {

// 普通有参构造
ThreadPool::ThreadPool(size_t threads)
    : stop_(false)
    , state_(ThreadPoolState::RUNNING)
    , tasks_completed_(0)
    , tasks_failed_(0)
    , active_threads_(0)
    , total_task_time_(0.0)
    , current_threads_(0)
{
    // 使用默认配置，但设置核心线程数和最大线程数为指定值
    config_.core_threads = threads;
    config_.max_threads = threads;
    config_.max_queue_size = 0;  // 无限制
    
    // 预分配容器空间，避免动态扩容
    workers_.reserve(threads);
    thread_last_active_.resize(threads);
    
    // 创建工作线程
    for(size_t i = 0; i < threads; ++i) {
        workers_.emplace_back(&ThreadPool::worker_thread, this); // 创建工作线程
        thread_last_active_[i] = std::chrono::steady_clock::now();
    }
    current_threads_ = threads;
}

// 有线程池配置参数的构造
ThreadPool::ThreadPool(const ThreadPoolStruct& config)
    : config_(config)
    , stop_(false)
    , state_(ThreadPoolState::RUNNING)
    , tasks_completed_(0)
    , tasks_failed_(0)
    , active_threads_(0)
    , total_task_time_(0.0)
    , current_threads_(0)
{
    // 为最大线程数预分配空间
    workers_.reserve(config_.max_threads);
    thread_last_active_.resize(config_.max_threads);
    
    // 只创建核心线程，其他线程按需创建
    for(size_t i = 0; i < config_.core_threads; ++i) {
        workers_.emplace_back(&ThreadPool::worker_thread, this); // 创建工作线程
        thread_last_active_[i] = std::chrono::steady_clock::now();
    }
    current_threads_ = config_.core_threads;
}

// 工作线程主函数，线程池的核心函数
void ThreadPool::worker_thread() {
    // 获取当前线程ID并转换为字符串，用于后期的日志标识，方便调试
    std::thread::id thread_id = std::this_thread::get_id();
    std::ostringstream oss;
    oss << thread_id;
    std::string thread_id_str = oss.str();
    
    // 记录线程最后活跃时间，用于超时管理
    auto last_active = std::chrono::steady_clock::now();
    
    while(true) {
        TaskWrapper task_wrapper{};  // 初始化空任务包装器
        {
            std::unique_lock<std::mutex> lock(queue_mutex);

            // 让线程在指定条件下等待，等待条件是：线程池停止，线程池运行状态且有新任务，线程池优雅关闭状态且有任务
            auto wait_timeout = config_.keep_alive_time; // 等待的最大时间
            bool has_task = condition_.wait_for(lock, wait_timeout, [this] {
                return stop_ || 
                       (state_ == ThreadPoolState::RUNNING && !tasks_.empty()) || 
                       (state_ == ThreadPoolState::SHUTTING_DOWN && !tasks_.empty());
            });
            
            // 线程回收，主要有以下条件：
            // 1. 没有获得任务，
            // 2. 当前线程数超过核心线程数，说明是非核心线程
            // 3. 距离上次活跃时间超过 keep_alive_time
            if(!has_task && current_threads_ > config_.core_threads) {
                auto now = std::chrono::steady_clock::now();
                if(now - last_active > config_.keep_alive_time) {
                    current_threads_--;
                    LOG_INFO("[ThreadPool] Worker thread {} exiting due to timeout, remaining threads: {}", 
                                thread_id_str, current_threads_.load());
                    return;
                }
            }
            
            // 线程池已经停止，且任务队列为空，线程退出
            if((stop_ || state_ == ThreadPoolState::STOPPED) && tasks_.empty()) {
                // LOG_INFO("[ThreadPool] Worker thread {} exiting", thread_id_str);
                current_threads_--;
                return;
            }

            if(state_ == ThreadPoolState::PAUSED) {
                continue;
            }
            
            // 确定需要完成任务
            if(!tasks_.empty()) {
                task_wrapper = std::move(const_cast<TaskWrapper&>(tasks_.top()));
                tasks_.pop(); // 获取优先级最高的任务
                last_active = std::chrono::steady_clock::now(); // 更新线程最后活跃时间
                
                LOG_INFO("[ThreadPool] Thread {} picked up task, queue size: {}, active threads: {}", 
                            thread_id_str, tasks_.size(), active_threads_.load() + 1);
                
                // 通知等待队列空间的生产者线程
                if(config_.max_queue_size > 0 && tasks_.size() < config_.max_queue_size) {
                    not_full_condition_.notify_one();
                }
            }
        } // 释放锁，在执行任务时不持有锁，减小锁的粒度
        
        // 开始执行任务
        if(task_wrapper.valid()) {
            auto start_time = std::chrono::high_resolution_clock::now();
            active_threads_++;  // 执行任务时才递增，避免在等待任务时递增, 用来统计当前活跃线程数，原子操作
            try {
                task_wrapper.execute(); 
                tasks_completed_++; // 任务完成，原子递增任务完成数
                
                auto end_time = std::chrono::high_resolution_clock::now();
                auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
                double duration_ms = duration.count() / 1000.0;
                LOG_INFO("[ThreadPool] Thread {} completed task successfully in {}ms, total completed: {}", 
                            thread_id_str, duration_ms, tasks_completed_.load());
                
            } catch(const std::exception& e) {
                tasks_failed_++;
                auto end_time = std::chrono::high_resolution_clock::now();
                auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
                double duration_ms = duration.count() / 1000.0;
                LOG_INFO("[ThreadPool] Thread {} task failed after {}ms, error: {}, total failed: {}", 
                            thread_id_str, duration_ms, e.what(), tasks_failed_.load());
            }
            
            auto end_time = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                total_task_time_ += duration.count() / 1000.0; // 转换为毫秒
            }
            active_threads_--;  // 原子递减活跃线程数
    
            if(state_ == ThreadPoolState::SHUTTING_DOWN && active_threads_ == 0 && tasks_.empty()) {
                condition_.notify_all();
            }
        }
    } // while(true)
}

// 暂停线程池
void ThreadPool::pause() {
    auto expected = ThreadPoolState::RUNNING;
    if(state_.compare_exchange_strong(expected, ThreadPoolState::PAUSED)) {
        condition_.notify_all();  // 唤醒所有等待的线程，让它们检查新状态
    }
}

// 恢复线程池
void ThreadPool::resume() {
    auto expected = ThreadPoolState::PAUSED;
    if(state_.compare_exchange_strong(expected, ThreadPoolState::RUNNING)) {
        condition_.notify_all();  // 唤醒所有线程开始处理任务
    }
}

//优雅关闭线程池
bool ThreadPool::shutdown(std::chrono::milliseconds wait_timeout_ms) {
    ThreadPoolState expected = ThreadPoolState::RUNNING;
    // 只有在运行状态才能进入关闭中状态
    if(!state_.compare_exchange_strong(expected, ThreadPoolState::SHUTTING_DOWN)) {
        // 如果已经关闭或已停止，返回true
        return state_ == ThreadPoolState::STOPPED;
    }
    
    // 通知所有线程继续处理队列中的任务
    condition_.notify_all();
    
    // 等待所有任务完成
    {
        std::unique_lock<std::mutex> lock(queue_mutex);
        bool tasks_completed = condition_.wait_for(lock, wait_timeout_ms, [this] {
            return tasks_.empty() && active_threads_ == 0;
        });
        
        if(!tasks_completed) { return false; }
        
        // 设置为已停止状态
        state_ = ThreadPoolState::STOPPED;
        stop_ = true;
    }
    
    // 通知所有线程退出
    condition_.notify_all();
    not_full_condition_.notify_all();
    
    // 等待所有线程结束
    for(std::thread &worker: workers_) {
        if(worker.joinable()) {
            worker.join();
        }
    }
    
    return true;
}

// 立即停止线程池
void ThreadPool::stop_now() {
    {
        std::unique_lock<std::mutex> lock(queue_mutex);
        state_ = ThreadPoolState::STOPPED;
        stop_ = true;
        
        // 清空任务队列 - 这些任务将被丢弃
        while(!tasks_.empty()) {
            tasks_.pop();
        }
    }
    
    // 通知所有线程
    condition_.notify_all();
    not_full_condition_.notify_all();
    
    // 等待所有线程结束
    for(std::thread &worker: workers_) {
        if(worker.joinable()) {
            worker.join();
        }
    }
}

// 获取线程池状态
ThreadPoolState ThreadPool::get_state() const noexcept {
    return state_;
}

// 获取线程池统计信息
ThreadPool::Stats ThreadPool::get_stats() const {
    Stats stats;
    stats.tasks_completed = tasks_completed_;
    stats.tasks_failed = tasks_failed_;
    stats.active_threads = active_threads_;
    std::lock_guard<std::mutex> lock(stats_mutex_);
    if(tasks_completed_ > 0) {
        stats.avg_task_time_ms = total_task_time_ / tasks_completed_;
    }
    return stats;
}

// 获取当前队列大小
size_t ThreadPool::queue_size() const noexcept {
    std::unique_lock<std::mutex> lock(queue_mutex);
    return tasks_.size();
}

// 析构函数
ThreadPool::~ThreadPool() {
    // 如果还未停止，立即停止
    if(state_ != ThreadPoolState::STOPPED) {
        stop_now();
    }
}

// 动态调整线程数量
void ThreadPool::adjust_thread_count() {
    // 在queue_mutex已锁定的情况下调用
    if(current_threads_ < config_.max_threads && tasks_.size() > active_threads_) {
        size_t new_thread_id = current_threads_++;
        if(new_thread_id < thread_last_active_.size()) {
            thread_last_active_[new_thread_id] = std::chrono::steady_clock::now();
        }
        
        try {
            workers_.emplace_back(&ThreadPool::worker_thread, this); // 创建新的工作线程
        } catch(const std::exception& e) {
            // 创建失败，回滚计数
            current_threads_--;
        }
    }
}

} // namespace meeting_ctrl 