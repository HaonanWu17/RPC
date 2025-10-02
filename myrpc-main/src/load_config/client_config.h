#pragma once

#include <nlohmann/json.hpp>
#include "thread_pool_config.h"
#include "registry_config.h"

#include <string>
#include <fstream>
#include <cstdint>
#include <vector>
#include <memory>

namespace rpc {

    class ClientConfig {
    public:
        static ClientConfig &GetClient() {
            static ClientConfig instance;
            return instance;
        }

        ClientConfig() = default;
        ~ClientConfig() = default;
        ClientConfig(const ClientConfig &) = delete;
        ClientConfig& operator=(const ClientConfig &) = delete;
        ClientConfig(ClientConfig &&) = delete;
        ClientConfig& operator=(ClientConfig &&) = delete;

        void SetZkNamespace(const std::string& zk_namespace) { zk_namespace_ = zk_namespace; }
        void SetZkHost(const std::string& zk_host) { zk_host_ = zk_host; }
        void SetZkPort(int zk_port) { zk_port_ = zk_port; }
        void SetTimeout(int timeout_ms) { timeout_ms_ = timeout_ms; }
        void SetRetryTimes(int retry_times) { retry_times_ = retry_times; }
        void SetServerPort(int server_port) { server_port_ = server_port; }

        const std::string& GetZkNamespace() const { return zk_namespace_; }
        const std::string& GetZkHost() const { return zk_host_; }
        int GetZkPort() const { return zk_port_; }
        int GetTimeout() const { return timeout_ms_; }
        int GetRetryTimes() const { return retry_times_; }
        int GetServerPort() const { return server_port_; }

        bool InitClientConfig(const std::string& config_file);

    private:
        std::string zk_namespace_;    //在该命名空间的zookeeper寻找服务节点
        std::string zk_host_;         //zk的连接地址
        int zk_port_;                 //zk端口
        int timeout_ms_ = 3000;       //客户端超时（ms）
        int retry_times_ = 3;         //重连次数
        int server_port_ = 0;         //直连服务（不通过zk发现）
    };

} //namespace rpc
