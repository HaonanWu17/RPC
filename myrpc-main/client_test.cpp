
#include "logger.h"
#include "rpc_protocol.h"
#include "zstd_compress.h"
#include "aes_encrypt.h"

#include <nlohmann/json.hpp>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// 发送所有数据
static bool send_all(int fd, const void* buf, size_t len) {
    const char* p = static_cast<const char*>(buf);
    size_t left = len;
    while (left > 0) {
        ssize_t n = ::send(fd, p, left, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        p += n; left -= static_cast<size_t>(n);
    }
    return true;
}

// 阻塞+select 简单接收，超时则返回当前已收数据（默认 5s）
static bool recv_with_timeout_all(int fd, std::string& out, int timeout_ms = 5000) {
    char buf[4096];
    while (true) {
        fd_set rds;
        FD_ZERO(&rds);
        FD_SET(fd, &rds);
        timeval tv{};
        tv.tv_sec  = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        int ret = ::select(fd + 1, &rds, nullptr, nullptr, &tv);
        if (ret < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (ret == 0) {
            // 超时：认为已收完一条响应
            return true;
        }

        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n == 0) {
            // 对端关闭
            return true;
        }
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            return false;
        }
        out.append(buf, static_cast<size_t>(n));
    }
}

// 单次计算 RPC
static bool do_calculator_rpc(const std::string& ip,
                              uint16_t port,
                              uint32_t sequence_id,
                              const std::string& method,
                              int a, int b,
                              std::string& result_json_out)
{
    // 1) 组装 RpcRequest
    rpc::RpcRequest req;
    req.setSequenceId(sequence_id);
    req.setServiceName("CalculatorService"); 
    req.setMethodName(method);               

    nlohmann::json payload = { {"a", a}, {"b", b}, {"method", method} };
    req.setPayload(payload.dump());

    std::string req_bytes;
    if (!req.Serialize(req_bytes)) {
        LOG_ERROR("[client] serialize request failed (seq={})", sequence_id);
        return false;
    }

    // 2) 压缩 + 加密
    std::string compressed;
    if (!rpc::ZstdCompress::getInstance().CompressString(req_bytes, compressed)) {
        LOG_ERROR("[client] compress failed (seq={})", sequence_id);
        return false;
    }
    std::string encrypted;
    if (!rpc::AesEncrypt::getInstance().Encrypt(compressed, encrypted)) {
        LOG_ERROR("[client] encrypt failed (seq={})", sequence_id);
        return false;
    }

    // 3) TCP 建连
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        LOG_ERROR("[client] socket failed, errno={}", errno);
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    if (::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
        LOG_ERROR("[client] bad ip {}", ip);
        ::close(fd);
        return false;
    }
    if (::connect(fd, (sockaddr*)&addr, sizeof(addr)) != 0) {
        LOG_ERROR("[client] connect {}:{} failed, errno={}", ip, port, errno);
        ::close(fd);
        return false;
    }

    // 4) 发送密文并半关闭写端
    if (!send_all(fd, encrypted.data(), encrypted.size())) {
        LOG_ERROR("[client] send failed (seq={})", sequence_id);
        ::close(fd);
        return false;
    }
    ::shutdown(fd, SHUT_WR);

    // 5) 接收响应密文
    std::string resp_encrypted;
    if (!recv_with_timeout_all(fd, resp_encrypted, /*timeout_ms*/5000)) {
        LOG_ERROR("[client] recv failed (seq={})", sequence_id);
        ::close(fd);
        return false;
    }
    ::close(fd);

    // 6) 解密 → 解压 → 反序列化
    std::string resp_compressed;
    if (!rpc::AesEncrypt::getInstance().Decrypt(resp_encrypted, resp_compressed)) {
        LOG_ERROR("[client] decrypt failed (seq={})", sequence_id);
        return false;
    }
    std::string resp_bytes;
    if (!rpc::ZstdCompress::getInstance().DecompressString(resp_compressed, resp_bytes)) {
        LOG_ERROR("[client] decompress failed (seq={})", sequence_id);
        return false;
    }
    rpc::RpcResponse resp;
    if (!resp.Deserialize(resp_bytes)) {
        LOG_ERROR("[client] response deserialize failed (seq={})", sequence_id);
        return false;
    }

    // 7) 结果返回（服务端已经把 a/b/method/result/status/err 等封在 result_data）
    result_json_out = resp.getResultData();

    // 打印一条简洁日志
    LOG_INFO("[client] seq={}, err_code={}, err_msg={}",
             resp.getSequenceId(), resp.getErrorCode(), resp.getErrorMessage());
    return true;
}

int main(int argc, char* argv[]) {
    // 用法： ./client <ip> <port> <json_file>
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0]
                  << " <ip> <port> <json_file>\n";
        return 1;
    }

    // 日志
    Logger::GetLogger().Init("../logs");

    std::string ip   = argv[1];
    uint16_t port    = static_cast<uint16_t>(std::stoi(argv[2]));
    std::string path = argv[3];

    // 读取任务 JSON（数组，每个元素 {a,b,method}，不做大小写处理）
    std::ifstream fin(path);
    if (!fin.is_open()) {
        LOG_ERROR("[client] open json file failed: {}", path);
        return 2;
    }
    nlohmann::json arr = nlohmann::json::parse(fin, nullptr, /*allow_exceptions*/true);
    if (!arr.is_array()) {
        LOG_ERROR("[client] json root must be array");
        return 3;
    }

    uint32_t seq = 1;
    size_t ok = 0, fail = 0;
    for (const auto& item : arr) {
        int a = item.at("a").get<int>();
        int b = item.at("b").get<int>();
        std::string method = item.at("method").get<std::string>();

        std::string result_json;
        bool ok_one = do_calculator_rpc(ip, port, seq++, method, a, b, result_json);
        if (ok_one) {
            ++ok;
            // 这里直接输出服务端返回的 result_data（已经包含 a/b/method/result/status 等）
            std::cout << result_json << std::endl;
        } else {
            ++fail;
            nlohmann::json err = {
                {"status","ERROR"},
                {"a", a}, {"b", b}, {"method", method}
            };
            std::cout << err.dump() << std::endl;
        }
    }

    LOG_INFO("[client] done, ok={}, fail={}", ok, fail);
    return (fail == 0) ? 0 : 4;
}