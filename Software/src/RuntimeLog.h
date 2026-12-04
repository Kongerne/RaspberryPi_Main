#pragma once

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>

class RuntimeLog
{
public:
    static void info(std::string_view component, std::string_view message)
    {
        instance().write("INFO", component, message);
    }

    static void warning(std::string_view component, std::string_view message)
    {
        instance().write("WARN", component, message);
    }

    static void error(std::string_view component, std::string_view message)
    {
        instance().write("ERROR", component, message);
    }

    static std::string filePath()
    {
        return instance().path_.string();
    }

private:
    static constexpr std::uintmax_t MaxFileBytes = 10u * 1024u * 1024u;
    static constexpr int RetainedRotatedFiles = 3;

    std::filesystem::path path_;
    std::ofstream file_;
    std::mutex mutex_;
    std::uintmax_t currentSize_ = 0;

    RuntimeLog()
    {
        const char* configuredPath = std::getenv("RPI_LOG_FILE");
        path_ = configuredPath != nullptr && configuredPath[0] != '\0'
            ? configuredPath
            : "logs/server.log";

        std::error_code error;
        const auto parent = path_.parent_path();
        if (!parent.empty())
        {
            std::filesystem::create_directories(parent, error);
            if (error)
            {
                reportFileError("cannot create log directory", error);
                return;
            }
        }

        if (std::filesystem::exists(path_, error) && !error)
        {
            currentSize_ = std::filesystem::file_size(path_, error);
            if (error)
            {
                reportFileError("cannot read existing log size", error);
                return;
            }
        }
        else if (error)
        {
            reportFileError("cannot inspect log file", error);
            return;
        }

        openAppend();
    }

    static RuntimeLog& instance()
    {
        static RuntimeLog logger;
        return logger;
    }

    static void reportFileError(const char* operation, const std::error_code& error)
    {
        std::cerr << "Runtime log " << operation << ": " << error.message() << '\n';
    }

    void openAppend()
    {
        file_.clear();
        file_.open(path_, std::ios::out | std::ios::app);
        if (!file_)
        {
            std::cerr << "Runtime log cannot open " << path_.string() << '\n';
        }
    }

    void rotateIfNeeded(std::uintmax_t nextLineSize)
    {
        if (currentSize_ + nextLineSize <= MaxFileBytes)
        {
            return;
        }

        file_.close();
        std::error_code error;
        auto oldest = path_;
        oldest += "." + std::to_string(RetainedRotatedFiles);
        std::filesystem::remove(oldest, error);
        if (error)
        {
            reportFileError("cannot remove oldest rotated file", error);
            openAppend();
            return;
        }

        for (int index = RetainedRotatedFiles - 1; index >= 1; --index)
        {
            auto source = path_;
            source += "." + std::to_string(index);
            if (!std::filesystem::exists(source, error))
            {
                if (error)
                {
                    reportFileError("cannot inspect rotated file", error);
                    openAppend();
                    return;
                }
                continue;
            }

            auto destination = path_;
            destination += "." + std::to_string(index + 1);
            std::filesystem::rename(source, destination, error);
            if (error)
            {
                reportFileError("cannot rotate log file", error);
                openAppend();
                return;
            }
        }

        auto firstRotated = path_;
        firstRotated += ".1";
        std::filesystem::rename(path_, firstRotated, error);
        if (error)
        {
            reportFileError("cannot rotate current log file", error);
            openAppend();
            return;
        }

        currentSize_ = 0;
        openAppend();
    }

    void write(
        std::string_view level,
        std::string_view component,
        std::string_view message)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        const auto now = std::chrono::system_clock::now();
        const auto time = std::chrono::system_clock::to_time_t(now);
        const auto milliseconds =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                now.time_since_epoch()).count() % 1000;
        std::tm utcTime{};
#ifdef _WIN32
        gmtime_s(&utcTime, &time);
#else
        gmtime_r(&time, &utcTime);
#endif

        std::ostringstream line;
        line << std::put_time(&utcTime, "%Y-%m-%dT%H:%M:%S")
             << '.' << std::setw(3) << std::setfill('0') << milliseconds
             << "Z [" << level << "] [" << component << "] ";
        for (const char character : message)
        {
            line << (character == '\n' || character == '\r' ? ' ' : character);
        }
        const std::string record = line.str();

        if (!file_.is_open())
        {
            std::cerr << record << '\n';
            return;
        }

        rotateIfNeeded(record.size() + 1);
        if (!file_.is_open())
        {
            std::cerr << record << '\n';
            return;
        }

        file_ << record << '\n';
        file_.flush();
        if (!file_)
        {
            std::cerr << "Runtime log write failed for " << path_.string() << '\n';
            file_.close();
            file_.clear();
            std::cerr << record << '\n';
            return;
        }

        currentSize_ += record.size() + 1;
    }
};
