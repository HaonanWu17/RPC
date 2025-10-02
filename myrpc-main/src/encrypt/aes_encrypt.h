#pragma once
#include <string>
#include <vector>
#include <memory>

namespace rpc {

    class AesEncrypt {
    public:
        // 单例模式
        static AesEncrypt &getInstance() {
            static AesEncrypt instance;
            return instance;
        }

        // 加密数据
        bool Encrypt(const std::string &data, std::string &ciphertext);
        
        // 解密数据
        bool Decrypt(const std::string &encrypted_data, std::string &plaintext);

        AesEncrypt(const AesEncrypt &) = delete;
        AesEncrypt &operator=(const AesEncrypt &) = delete;

    private:

        AesEncrypt();
        ~AesEncrypt() = default;

        // 生成密钥
        std::string GenerateKey() const;
        
        // Base64编码
        std::string Base64Encode(const std::string &input) const;
        
        // Base64解码
        std::string Base64Decode(const std::string &input) const;
        
        // 移位加密算法
        std::string ShiftEncrypt(const std::string &input, const std::string &key) const;
        
        // 移位解密算法
        std::string ShiftDecrypt(const std::string &input, const std::string &key) const;

        // === 成员变量 ===
        std::string master_key_;                 // 主密钥 - 用于加密会话密钥
        static constexpr size_t KEY_LENGTH = 32; // 会话密钥长度（字节）
        static constexpr size_t BLOCK_SIZE = 16; // 加密块大小
    };

} 