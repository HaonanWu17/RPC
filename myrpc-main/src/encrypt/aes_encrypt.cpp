#include "aes_encrypt.h"
#include "logger.h"
#include "nlohmann/json.hpp"
#include <random>
#include <algorithm>
#include <stdexcept>
#include <sstream>
#include <fstream>
#include <iomanip>

namespace rpc {

    namespace {
        // Base64编码字符表
        const std::string BASE64_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

        // 生成指定长度的随机字节序列
        std::string GenerateRandomBytes(size_t length) {
            std::string result;
            result.reserve(length); // 预分配内存，提高性能
            std::random_device rd;  // 硬件随机数生成器
            std::mt19937 gen(rd()); // 使用随机设备作为种子
            std::uniform_int_distribution<> dis(0, 255); // 0-255的均匀分布
            for (size_t i = 0; i < length; ++i) {
                result.push_back(static_cast<char>(dis(gen)));
            }
            return result;
        }

        // 将字节数据转换为十六进制字符串（调试工具), 用于可视化
        std::string BytesToHexString(const std::string &data, size_t max_bytes = 32) {
            std::stringstream ss;
            ss << std::hex << std::uppercase << std::setfill('0');

            size_t bytes_to_show = std::min(data.size(), max_bytes);
            for (size_t i = 0; i < bytes_to_show; ++i) {
                // 将每个字节转换为两位十六进制数
                ss << std::setw(2) << static_cast<int>(static_cast<unsigned char>(data[i])) << " ";
            }

            if (data.size() > max_bytes) {
                ss << "..."; // 表示还有更多数据未显示
            }

            return ss.str();
        }
    } // namespace

    // 初始化主密钥 ： 使用固定的主密钥字符串，这个密钥用于加密每次生成的随机会话密钥
    AesEncrypt::AesEncrypt() {
        std::ifstream fin("../config/crypto.json");
        if (!fin.is_open()) {
            throw std::runtime_error("Failed to open config/crypto.json");
        }

        nlohmann::json j;
        fin >> j;
        if (!j.contains("crypto") || !j["crypto"].contains("master_key")) {
            throw std::runtime_error("Missing crypto.master_key in config/crypto.json");
        }
        master_key_ = j["crypto"]["master_key"].get<std::string>();

        if (master_key_.empty()) {
            throw std::runtime_error("Master key in config/crypto.json is empty");
        }

        if (master_key_.size() < KEY_LENGTH) {
            throw std::runtime_error("Master key too short, must be at least 32 characters");
        }
    }

    // Base64编码实现
    std::string AesEncrypt::Base64Encode(const std::string &input) const {
        std::string ret;
        int i = 0;
        int j = 0;
        unsigned char char_array_3[3]; // 存储3个原始字节
        unsigned char char_array_4[4]; // 存储4个编码后的6位值

        const unsigned char *bytes_to_encode =
            reinterpret_cast<const unsigned char *>(input.data());
        size_t in_len = input.length();

        // 主编码循环：每次处理3个字节
        while (in_len--) {
            char_array_3[i++] = *(bytes_to_encode++);
            if (i == 3) {
                // 将3个字节(24位)转换为4个6位值
                char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
                char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
                char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
                char_array_4[3] = char_array_3[2] & 0x3f;

                // 将6位值转换为Base64字符
                for (i = 0; i < 4; i++) {
                    ret += BASE64_CHARS[char_array_4[i]];
                }
                i = 0;
            }
        }

        // 处理不足3字节的剩余数据
        if (i) {
            // 用'\0'补齐到3字节
            for (j = i; j < 3; j++) {
                char_array_3[j] = '\0';
            }

            // 转换为6位值
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);

            // 只编码有效的部分
            for (j = 0; j < i + 1; j++) {
                ret += BASE64_CHARS[char_array_4[j]];
            }

            // 用'='填充到4的倍数
            while ((i++ < 3)) {
                ret += '=';
            }
        }
        return ret;
    }

    // Base64解码实现
    std::string AesEncrypt::Base64Decode(const std::string &input) const {
        std::string ret;
        // 建立Base64字符到索引值的映射表
        std::vector<int> base64_map(256, -1);
        for (size_t i = 0; i < BASE64_CHARS.size(); i++) {
            base64_map[BASE64_CHARS[i]] = i;
        }

        size_t in_len = input.size();
        int i = 0;
        int j = 0;
        int in_ = 0;
        unsigned char char_array_4[4], char_array_3[3];

        // 主解码循环：每次处理4个Base64字符
        while (in_len-- && input[in_] != '=') {
            char_array_4[i++] = input[in_];
            in_++;
            if (i == 4) {
                // 将Base64字符转换为6位值
                for (i = 0; i < 4; i++) {
                    char_array_4[i] = base64_map[char_array_4[i]];
                }

                // 将4个6位值转换为3个8位字节
                char_array_3[0] = (char_array_4[0] << 2) + ((char_array_4[1] & 0x30) >> 4);
                char_array_3[1] = ((char_array_4[1] & 0xf) << 4) + ((char_array_4[2] & 0x3c) >> 2);
                char_array_3[2] = ((char_array_4[2] & 0x3) << 6) + char_array_4[3];

                for (i = 0; i < 3; i++) {
                    ret += char_array_3[i];
                }
                i = 0;
            }
        }

        // 处理剩余的字符（考虑填充）
        if (i) {
            for (j = i; j < 4; j++) {
                char_array_4[j] = 0;
            }

            for (j = 0; j < 4; j++) {
                char_array_4[j] = base64_map[char_array_4[j]];
            }

            char_array_3[0] = (char_array_4[0] << 2) + ((char_array_4[1] & 0x30) >> 4);
            char_array_3[1] = ((char_array_4[1] & 0xf) << 4) + ((char_array_4[2] & 0x3c) >> 2);
            char_array_3[2] = ((char_array_4[2] & 0x3) << 6) + char_array_4[3];

            // 只取有效的字节（排除填充）
            for (j = 0; j < i - 1; j++) {
                ret += char_array_3[j];
            }
        }
        return ret;
    }

    // 移位加密算法
    std::string AesEncrypt::ShiftEncrypt(const std::string &input, const std::string &key) const {
        std::string result;
        result.reserve(input.size()); // 预分配内存提高性能
        for (size_t i = 0; i < input.size(); ++i) {
            unsigned char c = input[i];                 // 原始字符
            unsigned char k = key[i % key.size()];      // 循环使用密钥
            unsigned char shift = (i % 256);            // 位置相关的偏移量
            
            // 三重混合：字符 + 密钥 + 位置偏移，使用模256确保结果在有效字节范围内
            result.push_back(static_cast<char>((c + k + shift) % 256));
        }
        return result;
    }

    // 移位解密算法
    std::string AesEncrypt::ShiftDecrypt(const std::string &input, const std::string &key) const {
        std::string result;
        result.reserve(input.size());

        for (size_t i = 0; i < input.size(); ++i) {
            unsigned char c = input[i];
            unsigned char k = key[i % key.size()];
            unsigned char shift = (i % 256);
            
            // 逆向操作：减去密钥和位置偏移，+512避免负数
            result.push_back(static_cast<char>((c - k - shift + 512) % 256));
        }
        return result;
    }

    // 加密主函数 - 实现双重加密机制
    bool AesEncrypt::Encrypt(const std::string &data, std::string &ciphertext) {
        try {
            if (data.empty()) {
                LOG_ERROR("Input data is empty");
                return false;
            }

            // 每次加密都生成新的随机密钥
            std::string session_key = GenerateRandomBytes(KEY_LENGTH);

            // 使用会话密钥加密实际数据
            std::string encrypted = ShiftEncrypt(data, session_key);

            // 使用主密钥加密会话密钥
            std::string encrypted_key = ShiftEncrypt(session_key, master_key_);

            // 组合加密后的密钥和数据(需要使用会话密钥解密)
            std::string combined = encrypted_key + encrypted;

            // 确保二进制数据可以在文本协议中安全传输
            ciphertext = Base64Encode(combined);

            return true;
        } catch (const std::exception &e) {
            LOG_ERROR("Encryption failed: {}", e.what());
            return false;
        }
    }

    // 解密主函数 - 双重解密机制
    bool AesEncrypt::Decrypt(const std::string &encrypted_data, std::string &plaintext) {
        try {
            // Base64解码
            std::string decoded = Base64Decode(encrypted_data);

            // 验证数据长度
            // 解码后的数据至少应该包含一个完整的加密会话密钥
            if (decoded.size() <= KEY_LENGTH) {
                LOG_ERROR("Decoded data too short: {} bytes, need > {} bytes",
                          decoded.size(), KEY_LENGTH);
                return false;
            }

            std::string encrypted_key = decoded.substr(0, KEY_LENGTH);
            std::string encrypted_data_part = decoded.substr(KEY_LENGTH);

            // 使用主密钥解密得到原始的会话密钥
            std::string session_key = ShiftDecrypt(encrypted_key, master_key_);

            // 使用恢复的会话密钥解密数据
            plaintext = ShiftDecrypt(encrypted_data_part, session_key);
            
            return true;
        } catch (const std::exception &e) {
            LOG_ERROR("Decryption failed: {}", e.what());
            return false;
        }
    }

}