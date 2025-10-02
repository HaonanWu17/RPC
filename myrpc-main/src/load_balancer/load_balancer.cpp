#include "load_balancer.h"
#include "random.h"
#include "round.h"
#include "weighted.h"
#include "logger.h"
#include <unordered_map>
#include <functional>

namespace rpc {

    // 负载均衡器工厂映射表
    std::mutex LoadBalancer::mutex_;
    std::shared_ptr<LoadBalancer> LoadBalancer::instance_ = nullptr;

    namespace {
        // 负载均衡器工厂函数
        struct BalancerFactory {
            static std::shared_ptr<LoadBalancer> createRandomBalancer() {
                return std::make_shared<RandomLoadBalancer>();
            }

            static std::shared_ptr<LoadBalancer> createRoundRobinBalancer() {
                return std::make_shared<RoundRobinLoadBalancer>();
            }

            static std::shared_ptr<LoadBalancer> createWeightedBalancer() {
                return std::make_shared<WeightedLoadBalancer>();
            }

            // 工厂映射表
            static const std::unordered_map<std::string, std::function<std::shared_ptr<LoadBalancer>()>> &getMap() {
                static const std::unordered_map<std::string, std::function<std::shared_ptr<LoadBalancer>()>>
                    map = {
                        {"random", createRandomBalancer},
                        {"round", createRoundRobinBalancer},
                        {"weighted", createWeightedBalancer}
                    };
                return map;
            }
        };
    }

    // 返回 Instance
    std::shared_ptr<LoadBalancer> LoadBalancer::getInstance() {
        if (!instance_) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!instance_) {
                instance_ = BalancerFactory::createRandomBalancer();
            }
        }
        return instance_; 
    }
    
    // 初始化
    bool LoadBalancer::initBalancer(const std::string &type) {
        // 通过工厂类的映射表查找对应的负载均衡器创建函数
        std::lock_guard<std::mutex> lock(mutex_);
        const auto &balancer_map = BalancerFactory::getMap();
        auto it = balancer_map.find(type);

        if (it != balancer_map.end()) {
            try {   
                // 如果查询到，则直接返回对应的
                instance_ = it->second();
                return true;
            } catch (const std::exception &err) {
                LOG_ERROR("Failed to initialize {} load balancer: {}", type, err.what());
                // 如果查询失败，则使用随机负载均衡器
                instance_ = BalancerFactory::createRandomBalancer();
                return false;
            }
        }

        // 用随机负载均衡兜底
        LOG_WARN("Unknown load balancer type: {}, falling back to random", type);
        instance_ = BalancerFactory::createRandomBalancer();
        return false;
    }

}