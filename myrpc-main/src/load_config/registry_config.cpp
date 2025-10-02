#include "registry_config.h"
#include "logger.h"
#include "nlohmann/json.hpp"
#include <fstream>
#include <iostream>

namespace rpc {

    bool ServiceRegistryConfig::InitRegistryConfig(const std::string& config_file) {
        std::ifstream file(config_file);
        if (!file.is_open()) {
            LOG_ERROR("Failed to open registry config: {}", config_file);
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
        
        std::string service_name;
        try {
            service_name = config["service_name"];
        } catch (const std::exception& err) {
            std::cerr << "Failed to load service_name: " << err.what() << std::endl;
            return false;
        }
        if (service_name.empty()) { LOG_ERROR("service_name is empty"); return false; }
        SetServiceName(service_name);

        std::string service_version;
        try {
            service_version = config["service_version"];
        } catch (const std::exception& err) {
            std::cerr << "Failed to load service_version: " << err.what() << std::endl;
            return false;
        }
        if (service_version.empty()) { LOG_ERROR("service_version is empty"); return false; }
        SetServiceVersion(service_version);

        nlohmann::json registry_nodes_json;
        try {
            registry_nodes_json = config["registry_nodes"];
        } catch (const std::exception& err) {
            LOG_ERROR("registry_nodes is empty");
            std::cerr << "Failed to load registry nodes: " << err.what() << std::endl;
            return false;
        }

        std::vector<ServiceRegistryInfo> tmp_registry_nodes;
        for (const auto& node : registry_nodes_json) {
            ServiceRegistryInfo tmp_node;
            if (!node.contains("ip_address") || !node.contains("port")) {
                LOG_ERROR("ip_address or port is empty");
                return false;
            }
            tmp_node.ip_address = node["ip_address"];
            tmp_node.port = node["port"];
            tmp_registry_nodes.push_back(tmp_node);
        }
        std::swap(registry_nodes_, tmp_registry_nodes);

        LOG_INFO("Loaded registry config: service={} version={} nodes={}", 
            service_name, service_version, registry_nodes_.size());

        return true;
    }

}  //namespace rpc