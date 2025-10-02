#pragma once

#include <iostream>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <thread>
#include <sstream>

#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"
#include "spdlog/sinks/daily_file_sink.h"
#include "fmt/format.h"

// 日志宏定义
#define LOG_TRACE(...)     SPDLOG_TRACE(__VA_ARGS__)      //详细信息
#define LOG_DEBUG(...)     SPDLOG_DEBUG(__VA_ARGS__)      //调试信息
#define LOG_INFO(...)      SPDLOG_INFO(__VA_ARGS__)       //一般信息
#define LOG_WARN(...)      SPDLOG_WARN(__VA_ARGS__)       //警告信息
#define LOG_ERROR(...)     SPDLOG_ERROR(__VA_ARGS__)      //错误信息
#define LOG_CRITICAL(...)  SPDLOG_CRITICAL(__VA_ARGS__)   //致命信息

// 客户端日志宏定义
#define CLIENT_DEBUG(...)    SPDLOG_DEBUG("[CLIENT] " __VA_ARGS__)
#define CLIENT_INFO(...)     SPDLOG_INFO("[CLIENT] " __VA_ARGS__)
#define CLIENT_WARN(...)     SPDLOG_WARN("[CLIENT] " __VA_ARGS__)
#define CLIENT_ERROR(...)    SPDLOG_ERROR("[CLIENT] " __VA_ARGS__)
#define CLIENT_CRITICAL(...) SPDLOG_CRITICAL("[CLIENT] " __VA_ARGS__)

//为线程id实现模版特化方便输出
template <>
struct fmt::formatter<std::thread::id>: fmt::formatter<std::string> {   
    template <typename fmt_context>
    auto format(const std::thread::id& id, fmt_context& f_ct) const {
        std::ostringstream oss;
        oss << id;
        return fmt::formatter<std::string>::format(oss.str(), f_ct);
    }
};

class Logger {
public:
    // 返回全局唯一的 Logger
    static Logger& GetLogger() {
        static Logger instance;
        return instance;
    }

    bool Init(const std::string& log_dir = "../logs") {
        try {
            // 创建日志目录
            std::filesystem::path log_path(log_dir);
            if (!std::filesystem::exists(log_path)) {
                if (!std::filesystem::create_directories(log_path)) {
                    std::cerr << "Failed to create log directory" << std::endl;
                    return false;
                }
            }

            // 创建控制台
            auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
            if (!console) {
                std::cerr << "Failed to create console" << std::endl;
                return false;
            }

            // 创建日志记录器
            std::string record_path = log_dir + "/daily_log.log";
            auto record = std::make_shared<spdlog::sinks::daily_file_sink_mt>(record_path, 0, 0);
            if (!record) {
                std::cerr << "Failed to create log recorder" << std::endl;
                return false;
            }

            // 将控制台和日志记录器绑定到同一Logger
            std::vector<spdlog::sink_ptr> sinks {console, record};
            logger_ = std::make_shared<spdlog::logger>("main_logger", sinks.begin(), sinks.end());
            if (!logger_) {
                std::cerr << "Failed to create logger" << std::endl;
                return false;
            }

            // 设置日志输出格式与最低输出级别
            logger_->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%t] %v");
            logger_->set_level(spdlog::level::trace);

            // 设置为默认Logger
            spdlog::set_default_logger(logger_);

            // 测试日志是否可写
            try {
                // LOG_INFO("Logger write test");
                // CLIENT_INFO("Client logger write test");
            } catch (const std::exception& err) {
                std::cerr << "Failed to write log: " << err.what() << std::endl;
                return false;
            }

            return true;

        } catch (const std::exception& err) {
            std::cerr << "Logger initialization failed: " << err.what() << std::endl;
            return false;
        }
    }

private:
    Logger() = default;
    ~Logger() = default;
    Logger(const Logger& other) = delete;               //禁用拷贝构造
    Logger& operator=(const Logger& other) = delete;    //禁用赋值运算符
    std::shared_ptr<spdlog::logger> logger_;
};