#include "service_registry.h"
#include "logger.h"
#include <zookeeper/zookeeper.h>
#include <iostream>
#include <thread>
#include <chrono>
#include <stdexcept>

const std::string ServiceRegistry::ROOT_PATH_ = "/rpc";

ServiceRegistry::ServiceRegistry(const std::string& zk_hosts): is_connected_(false) {
    zoo_set_debug_level(ZOO_LOG_LEVEL_ERROR);  //设置日志级别为error减少噪音

    zk_handle_ = zookeeper_init(zk_hosts.c_str(), globalWatcher, 10000, 0, this, 0);
    if(!zk_handle_) {
        throw std::runtime_error("Failed to initialize zookeeper");
    }

    // 睡眠轮询，等待建立连接
    int retry = 0;
    while (!is_connected_ && retry < 10) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        retry++;
    }
    if (!is_connected_) throw std::runtime_error("ZooKeeper connect timeout");
}

ServiceRegistry::~ServiceRegistry() {
    if (zk_handle_) {
        try {
            zookeeper_close(zk_handle_);
            zk_handle_ = nullptr;
        } catch (const std::exception& err) {
            std::cerr << "Exception in closing ZooKeeper handle: " << err.what() << std::endl;
            zk_handle_ = nullptr;
        } catch (...) {
            std::cerr << "Unknown exception in closing ZooKeeper handle" << std::endl;
            zk_handle_ = nullptr;
        }
    }
}

bool ServiceRegistry::registerService(const std::string& service_name, const std::string& service_address) {
    if (!isConnected() || !zk_handle_) {
        LOG_ERROR("Not connected to ZooKeeper");
        return false;
    }

    //创建永久服务目录
    std::string service_path = ROOT_PATH_ + "/" + service_name;
    if (!ensurePath(service_path)) {
        LOG_ERROR("Failed to ensure service path: {}", service_path);
        return false;
    }

    //创建临时服务实例节点
    std::string instance_path = service_path + "/" + service_address;
    return createNode(instance_path, service_address, ZOO_EPHEMERAL);
}

void ServiceRegistry::globalWatcher(zhandle_t* zk_handle, int type, int state, const char* path, void* context) {
    if (!context) return;
    ServiceRegistry* registry = static_cast<ServiceRegistry*>(context);
    if (type == ZOO_SESSION_EVENT) {
        if (state == ZOO_CONNECTED_STATE) {
            registry->is_connected_ = true;
            LOG_INFO("Connected to ZooKeeper");
        } else {
            registry->is_connected_ = false;
            LOG_WARN("Disconnected from ZooKeeper");
        }
    }
}

bool ServiceRegistry::createNode(const std::string& path, const std::string& data, int flags) {
    if (path.empty()) {
        LOG_ERROR("Path is empty");
        return false;
    }

    if (!zk_handle_) {
        LOG_ERROR("ZooKeeper handle is null");
        return false;
    }

    //创建临时服务实例节点
    int ret = zoo_create(zk_handle_, path.c_str(), data.c_str(),
                         data.length(), &ZOO_OPEN_ACL_UNSAFE,
                         flags, NULL, 0);

    if (ret == ZOK) {
        LOG_INFO("Successfully created service instance node: {}", path);
        return true;
    }
    else if (ret == ZNODEEXISTS) {
        LOG_WARN("Service instance node already exists: {}", path);
        return true; 
    }
    else {
        LOG_ERROR("Failed to create service instance node: {}, error: {}", path, zerror(ret));
        return false;
    }
}

bool ServiceRegistry::ensurePath(const std::string& path) {
    if (path.empty()) {
        LOG_ERROR("Path is empty");
        return false;
    }

    if (!zk_handle_) {
        LOG_ERROR("ZooKeeper handle is null");
        return false;
    }

    //递归检查父路径是否存在
    size_t pos = path.find_last_of('/');
    if (pos != std::string::npos && pos > 0) {
        std::string parent = path.substr(0, pos);
        if (!parent.empty() && !ensurePath(parent)) {
            LOG_ERROR("Failed to create parent path: {}", parent);
            return false;
        }
    }

    // 使用同步API检查节点是否存在
    struct Stat stat;
    int ret = zoo_exists(zk_handle_, path.c_str(), 0, &stat);

    if (ret == ZOK) {
        return true;
    } else if (ret == ZNONODE) {
        ret = zoo_create(zk_handle_, path.c_str(), "", 
                        0, &ZOO_OPEN_ACL_UNSAFE, 
                        0, NULL, 0);     // flags=0 表示持久节点

        if (ret == ZOK) {
            return true;
        } else if (ret == ZNODEEXISTS) {
            return true;
        } else {
            LOG_ERROR("Failed to create persistent path: {}, error: {}", path, zerror(ret));
            return false;
        }
    } else {
        LOG_ERROR("Failed to check persistent path: {}, error: {}", path, zerror(ret));
        return false;
    }
}

bool ServiceRegistry::isConnected() const {
    return is_connected_ && (zk_handle_ != nullptr);
}

