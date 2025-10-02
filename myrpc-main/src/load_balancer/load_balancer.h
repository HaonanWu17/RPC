#pragma once

#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <functional>

namespace rpc {

    class RandomLoadBalancer;
    class RoundRobinLoadBalancer;
    class WeightedLoadBalancer;

    class LoadBalancer {
    public:
        virtual ~LoadBalancer() = default;
        virtual std::string select(const std::vector<std::string> &instances) = 0;

        // 单例接口
        static std::shared_ptr<LoadBalancer> getInstance();
        static bool initBalancer(const std::string& type = "random");

    protected:
        LoadBalancer() noexcept = default;

    private:
        static std::shared_ptr<LoadBalancer> instance_;
        static std::mutex mutex_;

        LoadBalancer(const LoadBalancer &) = delete;
        LoadBalancer &operator=(const LoadBalancer &) = delete;
    };

} //namespace rpc