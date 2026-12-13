#pragma once

#include <fstream>
#include <iostream>
#include <memory>
#include <ostream>
#include <string>

enum class LogLevel { Debug, Info, Warning, Error, Alert };

std::string to_string(LogLevel level);

struct LogEvent {
    std::string timestamp;
    LogLevel level = LogLevel::Info;
    std::string source;
    std::string message;

    LogEvent();
    LogEvent(LogLevel level, std::string source, std::string message);
    static std::string current_timestamp();
};

class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;
    virtual std::string format(const LogEvent& event) const = 0;
    virtual std::string name() const = 0;
};

class TextFormatter final : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
    std::string name() const override { return "text"; }
};

class JsonFormatter final : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
    std::string name() const override { return "json"; }
};

class CsvFormatter final : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
    std::string name() const override { return "csv"; }
};

std::unique_ptr<ILogFormatter> create_formatter(const std::string& type);

class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void log(const LogEvent& event) = 0;
    virtual void write(const std::string& formatted_line) = 0;
    virtual void setFormatter(std::unique_ptr<ILogFormatter> formatter) = 0;
    virtual std::string name() const = 0;
};

class NullLogger final : public ILogger {
public:
    explicit NullLogger(std::unique_ptr<ILogFormatter> formatter = nullptr);
    void log(const LogEvent& event) override;
    void write(const std::string& formatted_line) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    std::string name() const override { return "null"; }
private:
    std::unique_ptr<ILogFormatter> formatter_;
};

class ConsoleLogger final : public ILogger {
public:
    explicit ConsoleLogger(std::unique_ptr<ILogFormatter> formatter,
                           std::ostream& out = std::cout);
    void log(const LogEvent& event) override;
    void write(const std::string& formatted_line) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    std::string name() const override { return "console"; }
private:
    std::unique_ptr<ILogFormatter> formatter_;
    std::ostream* out_;
};

class FileLogger final : public ILogger {
public:
    FileLogger(std::string filename, std::unique_ptr<ILogFormatter> formatter);
    ~FileLogger() override = default;
    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;
    FileLogger(FileLogger&&) = delete;
    FileLogger& operator=(FileLogger&&) = delete;

    void log(const LogEvent& event) override;
    void write(const std::string& formatted_line) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    std::string name() const override { return "file"; }
private:
    std::string filename_;
    std::ofstream file_;
    std::unique_ptr<ILogFormatter> formatter_;
};

class LoggingProxy final : public ILogger {
public:
    LoggingProxy(std::unique_ptr<ILogger> logger,
                 std::unique_ptr<ILogFormatter> formatter);

    void log(const LogEvent& event) override;
    void write(const std::string& formatted_line) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void setLogger(std::unique_ptr<ILogger> logger);
    void setLoggerFromString(const std::string& type,
                             const std::string& filename = std::string());
    void setFormatterFromString(const std::string& type);

    std::string name() const override;
    std::string logger_name() const;
    std::string formatter_name() const;

private:
    std::unique_ptr<ILogger> currentLogger_;
    std::unique_ptr<ILogFormatter> formatter_;
};

void log_safely(const std::shared_ptr<ILogger>& logger, LogEvent event) noexcept;
