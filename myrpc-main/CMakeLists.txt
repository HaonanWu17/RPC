cmake_minimum_required(VERSION 3.10)
project(cookrpc VERSION 1.0)

# 确保使用 vcpkg
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
        CACHE STRING "Vcpkg toolchain file")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
    
    # 添加编译定义
    add_definitions(-DTHREADED)
    add_definitions(-DZK_DEPRECATED=1)
endif()

# 使用 vcpkg 查找所有依赖
find_package(Protobuf CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(cryptopp CONFIG REQUIRED)

# ZooKeeper configuration - 确保使用系统库和头文件
find_library(ZOOKEEPER_LIB NAMES zookeeper_mt 
    PATHS /usr/lib/x86_64-linux-gnu /usr/lib 
    NO_DEFAULT_PATH)
find_path(ZOOKEEPER_INCLUDE zookeeper/zookeeper.h 
    PATHS /usr/include 
    NO_DEFAULT_PATH)

# 如果系统版本没找到，再尝试 vcpkg
if(NOT ZOOKEEPER_LIB)
    find_library(ZOOKEEPER_LIB NAMES zookeeper_mt zookeeper 
        PATHS /root/vcpkg/installed/x64-linux/lib)
endif()
if(NOT ZOOKEEPER_INCLUDE)
    find_path(ZOOKEEPER_INCLUDE zookeeper/zookeeper.h 
        PATHS /root/vcpkg/installed/x64-linux/include)
endif()

# 设置源代码目录
set(RPC_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src)

# 收集公共源文件（排除 core 目录，因为它包含 main 文件）
file(GLOB_RECURSE COMMON_SOURCES
    "${RPC_SOURCE_DIR}/compress/*.cpp"
    "${RPC_SOURCE_DIR}/load_balancer/*.cpp"
    "${RPC_SOURCE_DIR}/encrypt/*.cpp"
    "${RPC_SOURCE_DIR}/load_config/*.cpp"
    "${RPC_SOURCE_DIR}/network/*.cpp"
    "${RPC_SOURCE_DIR}/protocol/*.cpp"
    "${RPC_SOURCE_DIR}/zookeeper/*.cpp"
    "${RPC_SOURCE_DIR}/service/*.cpp"
    "${RPC_SOURCE_DIR}/thread_pool/*.cpp"
    "${RPC_SOURCE_DIR}/serializer/*.cpp"
    "${CMAKE_SOURCE_DIR}/utils/*.cpp"
    "${CMAKE_SOURCE_DIR}/protos/*.cc"

)

# 过滤掉测试文件和 demo 文件
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*test.*\\.cpp$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*demo.*\\.cpp$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*main\\.cpp$")

# 收集客户端和服务器特定源文件
set(CLIENT_SOURCES
    ${RPC_SOURCE_DIR}/core/rpc_client.cpp
    ${RPC_SOURCE_DIR}/core/client_main.cpp
)

set(SERVER_SOURCES
    ${RPC_SOURCE_DIR}/core/servers_main.cpp
)

set(STRESS_TEST_SOURCES
    ${RPC_SOURCE_DIR}/core/rpc_client.cpp
    ${RPC_SOURCE_DIR}/tools/stress_test_client.cpp
)

# 创建可执行文件
add_executable(rpc_server 
    ${COMMON_SOURCES}
    ${SERVER_SOURCES}
)

add_executable(rpc_client 
    ${COMMON_SOURCES}
    ${CLIENT_SOURCES}
)

# add_executable(client_main 
#     ${COMMON_SOURCES}
#     ${RPC_SOURCE_DIR}/core/rpc_client.cpp
#     ${RPC_SOURCE_DIR}/core/client_main.cpp
# )

add_executable(stress_test_client 
    ${COMMON_SOURCES}
    ${STRESS_TEST_SOURCES}
)

# 设置包含目录和链接库
foreach(target rpc_server rpc_client stress_test_client)
    target_include_directories(${target} PRIVATE
        ${PROJECT_SOURCE_DIR}
        ${RPC_SOURCE_DIR}
        ${RPC_SOURCE_DIR}/compress
        ${RPC_SOURCE_DIR}/load_balancer
        ${RPC_SOURCE_DIR}/core
        ${RPC_SOURCE_DIR}/encrypt
        ${RPC_SOURCE_DIR}/load_config
        ${RPC_SOURCE_DIR}/network
        ${RPC_SOURCE_DIR}/protocol
        ${RPC_SOURCE_DIR}/zookeeper
        ${RPC_SOURCE_DIR}/serializer
        ${RPC_SOURCE_DIR}/service
        ${RPC_SOURCE_DIR}/thread_pool
        ${CMAKE_SOURCE_DIR}/utils
        ${CMAKE_SOURCE_DIR}/protos
        ${Protobuf_INCLUDE_DIRS}
        ${ZOOKEEPER_INCLUDE}
    )

    target_link_libraries(${target} PRIVATE
        cryptopp::cryptopp
        protobuf::libprotobuf
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        ${ZOOKEEPER_LIB}
        pthread
        rt
        m
        $<IF:$<TARGET_EXISTS:zstd::libzstd_shared>,zstd::libzstd_shared,zstd::libzstd_static>
    )

    target_compile_options(${target} PRIVATE
        -Wno-deprecated-declarations
        -Wno-unused-parameter
    )

    target_compile_definitions(${target} PRIVATE
        THREADED
        ZK_DEPRECATED=1
    )
endforeach()