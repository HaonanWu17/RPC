// main.cpp
#include "logger.h"
#include "zk_manager.h"               // rpc::ZkManager
#include "load_balancer.h"            // rpc::LoadBalancer
#include "registry_config.h"          // rpc::ServiceRegistryConfig
#include "thread_pool_singleton.h"    // meeting_ctrl::ThreadPoolSingleton

#include "service_manager.h"          // rpc::ServiceManager
#include "calculator.h"               // 四则运算 
#include "create_socket.h"            // rpc::CreateSocket
#include "connection_manager.h"       // rpc::ConnectionManager
#include "message_cycle.h"            // rpc::MessageCycle
#include "server_config.h"            // rpc::ServerConfig（用于读取监听配置）

#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <chrono>

int main() {
    // 1) 日志
    if (!Logger::GetLogger().Init("../logs")) {
        std::cerr << "Logger init failed\n";
        return 1;
    }
    LOG_INFO("===== bootstrap start =====");

    try {
        // 2) 读取并初始化 ZkManager（用客户端配置）
        nlohmann::json client_cfg;
        {
            std::ifstream f("../config/client.json");
            if (!f.is_open()) {
                LOG_ERROR("Open client.json failed");
                return 1;
            }
            client_cfg = nlohmann::json::parse(f);
        }
        rpc::ZkManager& zk = rpc::ZkManager::GetInstance();
        if (!zk.initZkManager(client_cfg)) {
            LOG_ERROR("ZkManager init failed");
            return 1;
        }
        LOG_INFO("ZkManager initialized");

        // 3) 读取并注册服务（用注册配置）
        rpc::ServiceRegistryConfig reg_cfg;
        if (!reg_cfg.InitRegistryConfig("../config/registry.json")) {
            LOG_ERROR("Load registry.json failed");
            return 1;
        }
        if (!zk.registerServicesFromConfig(&reg_cfg)) {
            LOG_ERROR("Register services from config failed");
            return 1;
        }
        LOG_INFO("Services registered: service={} version={} nodes={}",
                 reg_cfg.GetServiceName(),
                 reg_cfg.GetServiceVersion(),
                 reg_cfg.GetRegistryNodesSize());

        // 4) 初始化负载均衡器
        if (!rpc::LoadBalancer::initBalancer("round")) {
            LOG_WARN("LoadBalancer init fallback to random");
        } else {
            LOG_INFO("LoadBalancer initialized: round");
        }

        // 5) 初始化线程池
        if (!meeting_ctrl::ThreadPoolSingleton::init(4)) {
            LOG_WARN("ThreadPool already initialized, reuse it");
        }
        LOG_INFO("ThreadPool initialized with {} threads",
                 meeting_ctrl::ThreadPoolSingleton::getPoolSize());

        // 6) 注册业务服务（CalculatorService）
        {
            auto calc_service = std::make_shared<rpc::CalculatorService>();
            if (!rpc::ServiceManager::GetInstance().RegisterService(calc_service)) {
                LOG_ERROR("Register CalculatorService failed");
                return 1;
            }
            LOG_INFO("Service registered to ServiceManager: {}", calc_service->GetServiceName());
        }

        // 7) 读取服务端监听配置并创建监听 socket
        //    server_config.h 应提供 GetIp/GetPort/GetMaxConnections/GetTimeout 等
        rpc::ServerConfig server_cfg;
        if (!server_cfg.InitServerConfig("../config/server.json")) {
            LOG_ERROR("Load server.json failed");
            return 1;
        }
        auto listen_sock = rpc::CreateSocket::Create(server_cfg);
        if (!listen_sock) {
            LOG_ERROR("Create listen socket failed");
            return 1;
        }
        LOG_INFO("Server listening on {}:{} (max_conn={}, timeout_ms={})",
                 listen_sock->GetIp().empty() ? "0.0.0.0" : listen_sock->GetIp(),
                 listen_sock->GetPort(),
                 server_cfg.GetMaxConnections(),
                 server_cfg.GetTimeout());

        // 8) 事件循环与连接管理
        auto& conn_mgr = rpc::ConnectionManager::GetInstance();
        rpc::MessageCycle loop(&conn_mgr);
        if (!loop.AddListenFd(listen_sock->GetFd())) {
            LOG_ERROR("Add listen fd to epoll failed");
            return 1;
        }
        LOG_INFO("Listen fd {} added to epoll", listen_sock->GetFd());

        LOG_INFO("RPC server started. Press Ctrl+C to stop.");
        loop.Loop();  // 阻塞直到收到 SIGINT（MessageCycle 内部处理）

        // 9) 优雅收尾：事件循环退出后，关闭线程池、清理 ZK
        if (!meeting_ctrl::ThreadPoolSingleton::shutdown(std::chrono::seconds(5))) {
            LOG_WARN("ThreadPool shutdown timed out, destroying now");
            meeting_ctrl::ThreadPoolSingleton::destroy();
        }
        zk.cleanup();

        LOG_INFO("===== bootstrap end =====");
        return 0;

    } catch (const std::exception& e) {
        LOG_ERROR("Exception: {}", e.what());
        // 确保资源释放
        meeting_ctrl::ThreadPoolSingleton::destroy();
        rpc::ZkManager::GetInstance().cleanup();
        return 1;
    } catch (...) {
        LOG_ERROR("Unknown fatal error in main");
        meeting_ctrl::ThreadPoolSingleton::destroy();
        rpc::ZkManager::GetInstance().cleanup();
        return 1;
    }
}