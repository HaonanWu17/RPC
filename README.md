# 基于事件驱动与线程池的RPC框架 

本项目是一个高性能、可扩展的 C++ RPC 框架，采用事件驱动模型、Epoll + 非阻塞 I/O、线程池并发执行，并支持服务注册与发现、负载均衡、压缩与加密等高级特性。

# 核心特性
**⚡ 高并发事件驱动模型：基于 Epoll + 边缘触发 + 非阻塞 I/O**  
**🧵 多线程池并发执行：核心线程 + 临时线程动态伸缩**  
**🧭 服务注册与发现：通过 Zookeeper 实现服务注册与动态发现**  
**🔁 负载均衡策略：支持随机 / 轮询 / 加权轮询**  
**🔒 安全与高效传输：请求体支持 AES 加密、Zstd 压缩**  
**🧩 模块化架构设计：网络层、协议层、服务层分离，易于扩展**  
**🪶 优雅关闭与任务调度：线程池支持优雅退出、任务优先级与延迟执行**  

# 项目结构

```
rpc/
├── CMakeLists.txt
├── rpc_build.sh / stress_test.sh   # 普通测试脚本与压力测试脚本
├── src/
│   ├── network/
│   │   ├── connection.h / .cc      # 连接管理，支持异步读写
│   │   ├── create_socket.h / .cc   # socket 封装与复用
│   │   ├── message_cycle.h / .cc   # 消息循环队列
│   ├── thread_pool/
│   │   ├── thread_pool.h / .cc     # 动态线程池 + 任务队列
│   │   ├── thread_pool_singleton.h / .cc
│   ├── service/
│   │   ├── service.h / service_manager.h   # 服务端服务注册
│   ├── protocol/
│   │   ├── rpc_protocol.h / .cc    # 传输信息协议
│   ├── serializer/
│   │   ├── json/protobuf_serializer.h  # 序列化 / 反序列化
│   ├── load_balancer/
│   │   ├── load_balancer.h / .cc   # 抽象策略基类与实现
│   │   ├── random.h                # 随机策略
│   │   ├── round_robin.h           # 轮询策略
│   │   ├── weighted.h              # 加权轮询
│   ├── zookeeper/
│   │   ├── zk_manager.h / .cc      # Zookeeper 连接管理
│   │   ├── service_registry.h / .cc  # Zookeeper 服务注册与发现
│   ├── compress/
│   │   ├── zstd_compress.h / .cc   # Zstd 压缩 / 解压缩
│   ├── encrypt/
│   │   ├── aes_encrypt.h / .cc       # AES 加密 / 解密模块
│   ├── utils/
│   │   ├── logger.h                # 日志模块（spdlog）
│   ├── core/
│   │   ├── rpc_client.h / .cc     
│   │   ├── client_main .cc         # 客户端实现
│   │   ├── rpc_server.h / server_main.cc # 服务器实现
├── config/                      # 配置文件

```

# 技术概览

🔸 网络层（Network Layer）  
	•	采用 Epoll 边缘触发 + 非阻塞 I/O，实现高性能事件循环  
	•	每个客户端连接封装为一个 Connection 对象  
	•	单 Reactor 负责事件分发，线程池负责任务执行  

🔸 协议层（Protocol Layer）  
	•	每个请求包含：请求 ID（用于响应匹配），方法名，参数序列化数据  
	•	使用 Protobuf / JSON 序列化  
	•	支持压缩（Zstd）与加密（AES-CBC）  

🔸 负载均衡（Load Balancer）  
	•	策略模式实现三种负载均衡  
	•	Random：随机选择服务实例  
	•	Round Robin：循环轮询  
	•	Weighted Round Robin：基于权重分配流量  

🔸 服务注册与发现（Zookeeper）  
	•	每个服务实例启动时向 Zookeeper 注册节点    
	•	客户端注册后，订阅可用服务节点，自动更新服务列表  
	•	支持宕机节点清理  

🔸 线程池与任务调度  
	•	动态线程池：核心线程常驻 + 临时线程按需创建    
	•	任务队列支持：优先级执行，任务统计与监控  
	•	优雅关闭机制：执行完队列中所有任务后安全退出
