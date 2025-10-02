#pragma once

// 方便使用Zookeeper的C接口
#ifdef __cplusplus          
extern "C"
{
#endif
#include <zookeeper/zookeeper.h>
#include <zookeeper/zookeeper_version.h>
#include <zookeeper/proto.h>
#ifdef __cplusplus
}
#endif

#include <atomic>
#include <memory>
#include <string>
#include <chrono>
#include <mutex>
#include <vector>
#include <nlohmann/json.hpp>
#include "service_registry.h"  

class LoadBalancer;

namespace rpc {

    class ServiceRegistryConfig;

    class ZkManager {
    public:
        // 单例
        static ZkManager& GetInstance() {
            static ZkManager instance;
            return instance;
        }

        ~ZkManager();
        ZkManager(const ZkManager &) = delete;
        ZkManager &operator=(const ZkManager &) = delete;
        ZkManager(ZkManager &&) = delete;
        ZkManager &operator=(ZkManager &&) = delete;

        // 设置方法
        void setZkHost(const std::string& zk_host);
        void setZkPort(int zk_port);
        void setZkNamespace(const std::string& zk_namespace);
        void setZkRetryInterval(int retry_interval);

        // 服务注册方法
        bool registerService(const std::string &service_name, const std::string &service_address);
        bool registerServicesFromConfig(const rpc::ServiceRegistryConfig* registry_config);
        // 安全的 注册信息 访问方法，自动初始化
        ServiceRegistry* getOrCreateServiceRegistry();

        // 获取全部/单个服务器信息 （服务发现）
        std::vector<std::string> getAllServers(const std::string &zk_namespace);
        std::string getServer(const std::string &zk_namespace);
        void updateServersFromZk(const std::string &zk_namespace);
        bool ensureZkConnection();          //检查客户端是否连接到zk

        // 初始化方法
        bool initZkManager(const nlohmann::json &config);

        // 清理资源
        void cleanup();

    private:
        std::atomic<bool> is_running_;                        // 运行状态  
        std::chrono::seconds retry_interval_;                 // 重连时间间隔
        std::mutex mutex_;                                    // 互斥锁
        std::mutex servers_mutex_;                            // 服务列表专用互斥锁
        std::vector<std::string> servers_;                    // 服务节点列表
        zhandle_t* zk_client_;                                // 客户端的zk连接句柄

        // zk对外配置信息
        std::string zk_host_;                                   
        int zk_port_;
        std::string zk_namespace_;

        std::unique_ptr<ServiceRegistry> service_registry_;   //服务与zk建立连接

        // Zookeeper 回调
        ZkManager() : zk_client_(nullptr), is_running_(false), service_registry_(nullptr) {}
        static void globalWatcher(zhandle_t* zk_handle, int type, int state, 
                                const char* path, void* context); //全局回调

        // 内部创建 ServiceRegistry 的辅助方法
        bool createServiceRegistryIfNeeded();
    };

} //namespace rpc