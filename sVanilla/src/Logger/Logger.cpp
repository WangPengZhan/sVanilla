#include "Logger.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/async.h>

#include <cstddef>

namespace
{
constexpr std::size_t logFileMaxSize = 50 * 1024 * 1024;
constexpr std::size_t logRotatedFileCount = 10;
}  // namespace

std::string Logger::m_dir;

Logger& Logger::getInstance()
{
    static Logger m_logger;
    return m_logger;
}

void Logger::setLogDir(const std::string& dir)
{
    m_dir = dir;
}

void Logger::initLog()
{
    registerLogger(defaultName);
    registerLogger("Client");
    registerLogger("Network");
    registerLogger("Aria2Net");
    registerLogger("FFmpeg");
    registerLogger("SQLite");
    registerLogger("ThreadPool");
    registerLogger("Download");
    registerLogger("Plugin");
}

Logger::Logger()
{
    setLog();
    initLog();
}

Logger::~Logger()
{
    spdlog::shutdown();
}

void Logger::registerLogger(const std::string& logName)
{
    spdlog::rotating_logger_mt<spdlog::async_factory>(logName, m_dir + "log/" + logName + ".log", logFileMaxSize, logRotatedFileCount);
}

std::shared_ptr<spdlog::logger> Logger::get(const std::string& logName)
{
    return spdlog::get(logName);
}

void Logger::setLog()
{
    spdlog::init_thread_pool(32768, 1);
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e][thread %t][%g:%#,%!][%l] %v");
    setDebugLoggingEnabled(false);
    spdlog::flush_on(spdlog::level::err);
    spdlog::flush_every(std::chrono::seconds(5));
}

void Logger::setDebugLoggingEnabled(bool enabled)
{
#ifdef _DEBUG
    constexpr auto defaultLevel = spdlog::level::trace;
#else
    constexpr auto defaultLevel = spdlog::level::info;
#endif
    spdlog::set_level(enabled ? spdlog::level::debug : defaultLevel);
}
