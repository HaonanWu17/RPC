#pragma once
#include "load_balancer.h"
#include <map>
#include <atomic>

namespace rpc {

    class WeightedLoadBalancer : public LoadBalancer {
    public:
        WeightedLoadBalancer() : current_index_(0) {}

        std::string select(const std::vector<std::string> &instances) override {
            if (instances.empty()) {
                return "";
            }

            // 计算总权重
            int total_weight = 0;
            std::vector<int> effective_weights;
            effective_weights.reserve(instances.size());

            for (const auto& inst : instances) {
                auto it = weights_.find(inst);
                int w = (it != weights_.end() ? it->second : 1);
                effective_weights.push_back(w);
                total_weight += w;
            }

            if (total_weight <= 0) {
                return instances[0]; 
            }

            // 原子递增，取模
            int idx = current_index_.fetch_add(1) % total_weight;

            int cumulative = 0;
            for (size_t i = 0; i < instances.size(); ++i) {
                cumulative += effective_weights[i];
                if (idx < cumulative) {
                    return instances[i];
                }
            }
            return instances[0]; 
        }

        // 设置权重
        void setWeight(const std::string &instance, int weight) {
            weights_[instance] = (weight > 0 ? weight : 1); // 避免非法权重
        }

    private:
        std::atomic<int> current_index_;
        std::map<std::string, int> weights_;  // 保存每个实例的权重
    };

}