#include "zk_manager.h"
#include "load_balancer.h"
#include "registry_config.h"
#include "service_registry.h"
#include "logger.h"

#include <stdexcept>
#include <iostream>
#include <zookeeper/zookeeper.h>
#include <nlohmann/json.hpp>
#include <thread>
#include <cstring>

namespace rpc {

    //设置方法的实现
    //设置zookeeper主机地址
    void ZkManager::setZkHost(const std::string& zk_host) {
        std::lock_guard<std::mutex> lock(mutex_); 
        try {
            if (zk_host.empty()) {
                LOG_WARN("Empty host provided, using default");
                zk_host_ = "localhost";  // 提供合理的默认值
            } else {
                zk_host_ = zk_host;
            }
        } catch (const std::exception& err) {
            LOG_ERROR("Failed to set ZooKeeper host: {}", err.what());
            zk_host_ = "localhost";  // 出错时使用默认值，确保系统可用
        }
    }

    //设置zk端口
    void ZkManager::setZkPort(int zk_port) {
        std::lock_guard<std::mutex> lock(mutex_);
        zk_port_ = (zk_port > 0 && zk_port < 65536) ? zk_port : 2181;  // 端口范围验证
    }

    //设置zk命名空间
    void ZkManager::setZkNamespace(const std::string& zk_namespace) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (zk_namespace.empty()) {
            LOG_WARN("Empty namespace provided, using default");
            zk_namespace_ = "/rpc/rpc_server";  // 提供合理的默认值
        } else {
            zk_namespace_ = zk_namespace;
        }
    }

    //设置重连时间间隔
    void ZkManager::setZkRetryInterval(int retry_interval) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (retry_interval <= 0) {
            LOG_WARN("Invalid retry interval ({}), using default 5 seconds", retry_interval);
            retry_interval_ = std::chrono::seconds(5);
        } else {
            retry_interval_ = std::chrono::seconds(retry_interval);
        }
    }

    //封装service registry的创建逻辑
    bool ZkManager::createServiceRegistryIfNeeded() {
        try {
            std::string zk_conn_path = zk_host_ + ":" + std::to_string(zk_port_);
            service_registry_ = std::make_unique<ServiceRegistry>(zk_conn_path);

            if(!service_registry_->isConnected()) {
                LOG_ERROR("Failed to connect ServiceRegistry to ZooKeeper at {}", zk_conn_path);
                service_registry_.reset();  
                return false;
            }

            return true;
        } catch (const std::exception& err) {
            LOG_ERROR("Exception in creating ServiceRegistry: {}", err.what());
            service_registry_.reset();
            return false;
        }
    }

    ServiceRegistry* ZkManager::getOrCreateServiceRegistry() {
        // 使用双重检查锁定模式确保线程安全
        if (!service_registry_) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!service_registry_) {  // 再次检查
                if (!createServiceRegistryIfNeeded()) {
                    return nullptr;
                }
            }
        }
        return service_registry_.get();
    }

    //注册单个服务
    bool ZkManager::registerService(const std::string &service_name, const std::string &service_address) {
        try {
            ServiceRegistry* reg = getOrCreateServiceRegistry();
            if (!reg) {
                LOG_ERROR("Failed to create ServiceRegistry");
                return false;
            }

            if (reg->registerService(service_name, service_address)) {
                return true;
            } else {
                LOG_ERROR("Failed to register service");
                return false;
            }
        } catch (const std::exception& err) {
            LOG_ERROR("Exception in register one service: {}", err.what());
            return false;
        }
    }

    //从配置文件注册多个服务
    bool ZkManager::registerServicesFromConfig(const rpc::ServiceRegistryConfig* registry_config) {
        if (!registry_config || registry_config->GetRegistryNodesSize()==0) {
            LOG_ERROR("Failed to register services from config");
            return false;
        }

        try {
            ServiceRegistry* reg = getOrCreateServiceRegistry();
            if (!reg) {
                LOG_ERROR("Failed to create ServiceRegistry from config");
                return false;
            }

            const std::string &service_name = registry_config->GetServiceName();
            const auto& service_nodes = registry_config->GetRegistryNodes();

            for (const auto& node : service_nodes) {
                const std::string& service_address = node.ip_address + ":" + std::to_string(node.port);
                if (reg->registerService(service_name, service_address)) {
                    LOG_INFO("Successfully registered service: {} at {}", service_name, service_address);
                } else {
                    LOG_ERROR("Failed to register service: {} at {}", service_name, service_address);
                    return false;
                }
            }

            return true;

        } catch (const std::exception& err) {
            LOG_ERROR("Exception in register services from config: {}", err.what());
            return false;
        }
    }

    //检查客户端是否连接到zk
    bool ZkManager::ensureZkConnection() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!zk_client_) {
            std::string client_conn_path = zk_host_ + ":" + std::to_string(zk_port_);

            zk_client_ = zookeeper_init(client_conn_path.c_str(), globalWatcher, 10000, 0, this, 0);
            if(!zk_client_) {
                LOG_ERROR("Failed to initialize ZooKeeper client: {} (errno: {})",
                          strerror(errno), errno);
                return false;
            }
        }
        // 等待连接建立 - ZooKeeper连接是异步的
        int retry_count = 0;
        const int max_retries = 10;  
        
        while (retry_count++ < max_retries) {
            int state = zoo_state(zk_client_);
            // 连接成功
            if (state == ZOO_CONNECTED_STATE) {
                return true;
            }
            // 不可恢复的错误状态
            else if (state == ZOO_EXPIRED_SESSION_STATE ||
                    state == ZOO_AUTH_FAILED_STATE) {
                LOG_ERROR("Connection failed with state: {}", state);
                cleanup();
                return false;
            }
            // 短暂等待后重试
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        LOG_ERROR("Failed to connect after {} retries", max_retries);
        cleanup();
        return false;
    } 

    bool ZkManager::initZkManager(const nlohmann::json &config) {
        try {
            if (config.empty()) {
                LOG_ERROR("Empty configuration");
                return false;
            }

            // 安全地读取配置参数，提供合理的默认值
            try {
                std::string zk_host = config.value("zk_host", "localhost");
                setZkHost(zk_host);
                
                int zk_port = config.value("zk_port", 2181);
                setZkPort(zk_port);
               
                setZkNamespace(config.value("zk_namespace", "/rpc"));
                setZkRetryInterval(config.value("zk_retry_interval", 5));
            } catch (const nlohmann::json::exception &err) {
                LOG_ERROR("Failed to parse configuration: {}", err.what());
                cleanup();  
                return false;
            }

            // 尝试建立ZooKeeper连接
            bool is_connected = ensureZkConnection();

            // 双重检查：确保客户端和连接都正常
            if (!zk_client_) {
                LOG_ERROR("Failed to initialize ZooKeeper client: {}", strerror(errno));
                return false;
            }
            if (!is_connected) {
                LOG_ERROR("Failed to connect to ZooKeeper after retries");
                return false;
            }

            return true;
        } catch (const std::exception &err) {
            LOG_ERROR("Exception in initZkManager: {}", err.what());
            cleanup();  // 异常时确保资源被正确清理
            return false;
        }
    }

    void ZkManager::cleanup() {
        std::lock_guard<std::mutex> lock(mutex_);
        
        // 清理ServiceRegistry实例 
        service_registry_.reset();  
        
        // 清理ZooKeeper客户端连接
        if (zk_client_) {
            try {
                zookeeper_close(zk_client_);  // 正确关闭ZooKeeper连接
                zk_client_ = nullptr;
            } catch (const std::exception& e) {
                zk_client_ = nullptr; // 防止重复关闭
            } catch (...) {
                zk_client_ = nullptr; // 防止重复关闭
            }
        }

        // 清空服务缓存
        {
            std::lock_guard<std::mutex> lock(servers_mutex_);
            servers_.clear();
        }
        
        // 重置运行状态
        is_running_ = false;
    }

    ZkManager::~ZkManager() {
        cleanup();
    }

    void ZkManager::globalWatcher(zhandle_t* zk_handle, int type, int state, 
                                        const char* path, void* context) {
        if (!context) return;
        ZkManager* registry = static_cast<ZkManager*>(context);
        if (type == ZOO_SESSION_EVENT) {
            if (state == ZOO_CONNECTED_STATE) {
                registry->is_running_ = true;
                LOG_INFO("Client: Connected to ZooKeeper");
            } else {
                registry->is_running_ = false;
                LOG_WARN("Client: Disconnected from ZooKeeper");
            }
        }
    }

    //发现全部服务
    std::vector<std::string> ZkManager::getAllServers(const std::string &zk_namespace) {
        if (!ensureZkConnection()) {
            LOG_ERROR("ZooKeeper connection not available");
            return {};  
        }

        std::lock_guard<std::mutex> lock(servers_mutex_);  // 保护服务器列表的并发访问

        try {
            struct String_vector children = {0};  
            // 获取指定路径下的所有子节点（服务实例）
            int rc = zoo_get_children(zk_client_, zk_namespace.c_str(), 0, &children);
            if (rc != ZOK) {
                LOG_ERROR("Failed to get children: {}", zerror(rc));
                return {};
            }
            
            std::vector<std::string> servers;
            // 遍历每个子节点，获取服务器地址信息
            for (int i = 0; i < children.count; i++) {
                std::string node_path = zk_namespace + "/" + children.data[i];
                char buffer[1024];  // 足够大的缓冲区存储服务器地址
                int buffer_len = sizeof(buffer);

                // 获取节点的数据（存储的是服务器的IP:Port信息）
                int rc = zoo_get(zk_client_, node_path.c_str(), 0, buffer, &buffer_len, nullptr);
                if (rc == ZOK && buffer_len > 0) {
                    std::string server_ip(buffer, buffer_len);
                    servers.push_back(server_ip);
                } else {
                    // 单个节点失败不影响其他节点的处理
                    LOG_WARN("Failed to get data for node: {}, error: {}", node_path, zerror(rc));
                }
            }

            // 释放ZooKeeper分配的内存，防止内存泄漏
            deallocate_String_vector(&children);
            return servers;
        } catch (const std::exception &err) {
            LOG_ERROR("Exception in getAllServers: {}", err.what());
            return {};  
        }
    }

    //根据负载均衡 发现单个服务
    std::string ZkManager::getServer(const std::string &zk_namespace) {
        // 每次访问前更新服务器列表，确保使用最新信息
        updateServersFromZk(zk_namespace);
        std::lock_guard<std::mutex> lock(servers_mutex_);
        
        if (servers_.empty()) {
            LOG_ERROR("No available servers");
            return "";  
        }
        
        // 使用负载均衡器选择服务器，负载均衡类型是在 initBalancer 中设置的
        std::string server = LoadBalancer::getInstance()->select(servers_);
        return server;
    }

    void ZkManager::updateServersFromZk(const std::string &zk_namespace) {
        auto new_servers = getAllServers(zk_namespace);
        {
            std::lock_guard<std::mutex> lock(servers_mutex_);
            servers_ = std::move(new_servers);  // 使用move避免拷贝
        }
    }

} //namespace rpc