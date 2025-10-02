#pragma once

#include <string>
#include <vector>
#include <memory>
#include <zookeeper/zookeeper.h>

class ServiceRegistry {
public:
    ServiceRegistry(const std::string& zk_hosts);  //创建到zk的连接
    ~ServiceRegistry();

    bool registerService(const std::string& service_name, const std::string& service_address); //注册服务实例
    bool isConnected() const;

private:
    static void globalWatcher(zhandle_t* zk_handle, int type, int state, const char* path, void* context); //全局回调
    bool createNode(const std::string& path, const std::string& data, int flags = 0); //节点路径，节点数据，节点类型
    bool ensurePath(const std::string& path);    //检查创建服务节点的所需路径是否存在
    zhandle_t* zk_handle_;     //zookeeper连接句柄
    static const std::string ROOT_PATH_;      //所有服务的根路径
    bool is_connected_;
};