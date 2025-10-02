#pragma once

#include <nlohmann/json.hpp>
#include "thread_pool_config.h"
#include "registry_config.h"


#include <string>
#include <cstdint>
#include <vector>
#include <memory>

namespace rpc {

    class ServerConfig {
    public:
        // 单例模式
        static ServerConfig& GetServer() {
            static ServerConfig instance;
            return instance;
        }
        ServerConfig() {                                                   
            thread_pool_config_ = std::make_unique<ThreadPoolConfig>();
            service_registry_config_ = std::make_unique<ServiceRegistryConfig>();
        }

        ~ServerConfig() = default;
        ServerConfig(const ServerConfig &) = delete;
        ServerConfig& operator=(const ServerConfig &) = delete;
        ServerConfig(ServerConfig &&) = delete;
        ServerConfig& operator=(ServerConfig &&) = delete;

        void SetMaxConnections(uint16_t max_connections) { max_connections_ = max_connections; }
        void SetIp(const std::string &ip) { ip_ = ip; }
        void SetPort(uint16_t port) { port_ = port; }
        void SetTimeout(uint32_t timeout) { timeout_ = timeout; }
        void SetServersNamePrefix(const std::string& server_name_prefix) { server_name_prefix_ = server_name_prefix; }

        uint16_t GetMaxConnections() const { return max_connections_; }
        const std::string& GetIp() const { return ip_; }
        uint16_t GetPort() const { return port_; }
        uint32_t GetTimeout() const { return timeout_; }
        const std::string& GetServersNamePrefix() const { return server_name_prefix_; }
        const ThreadPoolConfig* GetThreadPoolConfig() const { return thread_pool_config_.get(); }
        const ServiceRegistryConfig* GetServiceRegistryConfig() const { return service_registry_config_.get(); }

        bool InitServerConfig(const std::string& config_file);

    private:
        uint16_t max_connections_ = 0;     //客户端最大连接数
        std::string ip_;                   //服务器ip地址
        uint16_t port_ = 0;                //监听端口
        uint32_t timeout_ = 0;             //超时时间
        std::string server_name_prefix_;  //服务器前缀名
        
        // 内嵌线程池配置和注册中心配置
        std::unique_ptr<ThreadPoolConfig> thread_pool_config_;
        std::unique_ptr<ServiceRegistryConfig> service_registry_config_;
    };

} //namespace rpc