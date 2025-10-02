#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <nlohmann/json.hpp>

namespace rpc {

    enum class LoadBalanceStrategy {
        RANDOM,             //随机选择服务节点
        ROUND_ROBIN,        //轮询选择服务节点    
        WEIGHT_ROUND_ROBIN  //加权轮询选择服务节点
    };

    struct ServiceRegistryInfo {
        std::string ip_address;
        uint16_t port;
    };

    class ServiceRegistryConfig {
    public:
        ServiceRegistryConfig() = default;
        ~ServiceRegistryConfig() = default;
        ServiceRegistryConfig(const ServiceRegistryConfig&) = delete;
        ServiceRegistryConfig(ServiceRegistryConfig&&) = delete;
        ServiceRegistryConfig& operator=(const ServiceRegistryConfig&) = delete;
        ServiceRegistryConfig& operator=(ServiceRegistryConfig&&) = delete;

        const std::vector<ServiceRegistryInfo>& GetRegistryNodes() const {return registry_nodes_;}
        size_t GetRegistryNodesSize() const {return registry_nodes_.size();}

        void SetServiceName(const std::string& service_name) {service_name_ = service_name;}
        const std::string& GetServiceName() const {return service_name_;}

        void SetServiceVersion(const std::string& service_version) {service_version_ = service_version;}
        const std::string& GetServiceVersion() const {return service_version_;}

        bool InitRegistryConfig(const std::string &config_file);

    private:
        std::vector<ServiceRegistryInfo> registry_nodes_;     //注册节点
        std::string service_name_;                            //服务名称
        std::string service_version_;                         //服务版本
    };

} //namespace rpc