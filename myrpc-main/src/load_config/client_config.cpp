#include "client_config.h"
#include "logger.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <iostream>

namespace rpc{

    bool ClientConfig::InitClientConfig(const std::string& config_file) {
        std::ifstream file(config_file);
        if (!file.is_open()) {
            LOG_ERROR("Failed to open client config: {}", config_file);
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

        SetZkNamespace(config.value("zk_namespace", "rpc"));
        SetZkHost(config.value("zk_host", "localhost"));
        SetZkPort(config.value("zk_port", 2181));
        SetTimeout(config.value("timeout_ms", 3000));
        SetRetryTimes(config.value("retry_times", 3));
        SetServerPort(config.value("server_port", 8989));

        return true;
    }

} //namespace rpc