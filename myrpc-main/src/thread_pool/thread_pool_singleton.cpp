#include "thread_pool_singleton.h"

namespace meeting_ctrl {

// 线程池单例实例的定义
std::unique_ptr<ThreadPool> ThreadPoolSingleton::instance_;

//保护单例操作的互斥锁定义
std::mutex ThreadPoolSingleton::mutex_;

} // namespace meeting_ctrl
