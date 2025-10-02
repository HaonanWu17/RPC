#include "thread_pool_config.h"
#include "logger.h"
#include "nlohmann/json.hpp"

namespace rpc {

    bool ThreadPoolConfig::InitThreadPoolConfig(const nlohmann::json& config) {
        try {

            uint16_t max_threads = config.value("max_threads", 10);
            if (max_threads == 0) { LOG_ERROR("max_threads invalid"); return false; }
            SetMaxThreads(max_threads);

            uint16_t core_threads = config.value("core_threads", 2);
            if (core_threads == 0) { LOG_ERROR("core_threads invalid"); return false; }
            SetCoreThreads(core_threads);

            uint32_t queue_size = config.value("queue_size", 100);
            if (queue_size == 0) { LOG_ERROR("queue_size invalid"); return false; }
            SetQueueSize(queue_size);

            uint32_t keep_alive_time = config.value("keep_alive_time", 10);
            if (keep_alive_time == 0) { LOG_ERROR("Invalid keep_alive_time"); return false; }
            SetKeepAliveTime(keep_alive_time);

            return true;

        } catch (const std::exception& err) {
            std::cerr << "Failed to initialize thread pool: " << err.what() << std::endl;
            return false;
        }
    }

} //namespace rpc