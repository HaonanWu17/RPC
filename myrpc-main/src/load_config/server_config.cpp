#include "server_config.h"
#include "logger.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <iostream>
#include "zk_manager.h"
#include "load_balancer.h"

namespace rpc {

    bool ServerConfig::InitServerConfig(const std::string& config_file) {
        try {

            std::ifstream file(config_file);
            if (!file.is_open()) {
                LOG_ERROR("Failed to open server config: {}", config_file);
                return false;
            }

            // 解析json文件
            nlohmann::json config;
            try {
                config = nlohmann::json::parse(file);
            } catch (const std::exception& err) {
                std::cerr << "Failed to parse config file: " << err.what() << std::endl;
                return false;
            }

            SetMaxConnections(config.value("max_connections", 1000));
            SetIp(config.value("ip", "0.0.0.0"));
            SetPort(config.value("port", 8989));
            SetTimeout(config.value("timeout", 3000));
            SetServersNamePrefix(config.value("servers_name_prefix", "rpc"));

            if (config.contains("service_registry_config")) {
                std::string registry_config_file = config.value("service_registry_config", "../config/registry.json");
                if (!service_registry_config_->InitRegistryConfig(registry_config_file)) {
                    LOG_ERROR("Failed to initialize registry config");
                    return false;
                }
            }

            if (config.contains("thread_pool_config")) {
                if (!thread_pool_config_->InitThreadPoolConfig(config["thread_pool_config"])) {
                    LOG_ERROR("Failed to initialize thread pool config");
                    return false;
                }
            }

            if (config.contains("scheduler")) {
                auto &zk_conn_handler = ZkManager::GetInstance();
                if (!zk_conn_handler.initZkManager(config["scheduler"])) {
                    LOG_ERROR("Failed to initialize zk conn handler");
                    return false;
                }
            }

            if (config.contains("load_balance_strategy")) {
                std::string strategy = config["load_balance_strategy"];
                if (!LoadBalancer::initBalancer(strategy)) {
                    LOG_ERROR("Failed to initialize load balancer with strategy: {}", strategy);
                    return false;
                }
            }

            return true;

        } catch (const std::exception& err) {
            std::cerr << "Failed to initialize server config: " << err.what() << std::endl;
            return false;
        }
    }

} //namespace rpc