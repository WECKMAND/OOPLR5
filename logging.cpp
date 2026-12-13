#include "logging.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

std::string lower_copy(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

std::string json_escape(const std::string& text) {
    std::string result;
    result.reserve(text.size() + 8);

    for (unsigned char ch : text) {
        switch (ch) {
        case '"':  result += "\\\""; break;
        case '\\': result += "\\\\"; break;
        case '\b': result += "\\b"; break;
        case '\f': result += "\\f"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default:
            if (ch < 0x20) {
                char buffer[7];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(ch));
                result += buffer;
            } else {
                result += static_cast<char>(ch);
            }
            break;
        }
    }
    return result;
}

std::string csv_escape(const std::string& text) {
    std::string result = text;
    for (char& ch : result) {
        if (ch == ';' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }
    return result;
}

std::string iso_timestamp(std::string timestamp) {
    const auto space = timestamp.find(' ');
    if (space != std::string::npos) {
        timestamp[space] = 'T';
    }
    return timestamp;
}

}  // namespace

std::string to_string(LogLevel level) {
    switch (level) {
    case LogLevel::Debug:   return "DEBUG";
    case LogLevel::Info:    return "INFO";
    case LogLevel::Warning: return "WARNING";
    case LogLevel::Error:   return "ERROR";
    case LogLevel::Alert:   return "ALERT";
    }
    return "INFO";
}

LogEvent::LogEvent() : timestamp(current_timestamp()) {
}

LogEvent::LogEvent(LogLevel level_, std::string source_, std::string message_)
    : timestamp(current_timestamp()), level(level_),
      source(std::move(source_)), message(std::move(message_)) {
}

std::string LogEvent::current_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);

    std::tm local{};
#if defined(_MSC_VER)
    localtime_s(&local, &time);
#elif defined(__unix__) || defined(__APPLE__)
    localtime_r(&time, &local);
#else
    if (const std::tm* value = std::localtime(&time)) {
        local = *value;
    }
#endif

    std::ostringstream out;
    out << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return out.str();
}

std::string TextFormatter::format(const LogEvent& event) const {
    std::ostringstream out;
    out << '[' << event.timestamp << "] ["
        << to_string(event.level) << "] ["
        << event.source << "] " << event.message;
    return out.str();
}

std::string JsonFormatter::format(const LogEvent& event) const {
    std::ostringstream out;
    out << "{\"timestamp\":\"" << json_escape(iso_timestamp(event.timestamp))
        << "\",\"level\":\"" << to_string(event.level)
        << "\",\"source\":\"" << json_escape(event.source)
        << "\",\"message\":\"" << json_escape(event.message) << "\"}";
    return out.str();
}

std::string CsvFormatter::format(const LogEvent& event) const {
    std::ostringstream out;
    out << csv_escape(event.timestamp) << ';'
        << to_string(event.level) << ';'
        << csv_escape(event.source) << ';'
        << csv_escape(event.message);
    return out.str();
}

std::unique_ptr<ILogFormatter> create_formatter(const std::string& type) {
    const std::string key = lower_copy(type);
    if (key == "text") return std::make_unique<TextFormatter>();
    if (key == "json") return std::make_unique<JsonFormatter>();
    if (key == "csv") return std::make_unique<CsvFormatter>();
    throw std::invalid_argument("Неизвестный формат журнала: " + type);
}

NullLogger::NullLogger(std::unique_ptr<ILogFormatter> formatter)
    : formatter_(std::move(formatter)) {
}

void NullLogger::log(const LogEvent&) {
}

void NullLogger::write(const std::string&) {
}

void NullLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    formatter_ = std::move(formatter);
}

ConsoleLogger::ConsoleLogger(std::unique_ptr<ILogFormatter> formatter,
                             std::ostream& out)
    : formatter_(std::move(formatter)), out_(&out) {
    if (!formatter_)
        throw std::invalid_argument("ConsoleLogger требует форматтер");
}

void ConsoleLogger::log(const LogEvent& event) {
    write(formatter_->format(event));
}

void ConsoleLogger::write(const std::string& formatted_line) {
    *out_ << formatted_line << '\n';
    if (!*out_)
        throw std::runtime_error("Ошибка записи журнала в консоль");
}

void ConsoleLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter)
        throw std::invalid_argument("Форматтер не может быть пустым");
    formatter_ = std::move(formatter);
}

FileLogger::FileLogger(std::string filename, std::unique_ptr<ILogFormatter> formatter)
    : filename_(std::move(filename)),
      file_(filename_, std::ios::out | std::ios::trunc),
      formatter_(std::move(formatter)) {
    if (!formatter_)
        throw std::invalid_argument("FileLogger требует форматтер");
    if (!file_.is_open())
        throw std::runtime_error("Не удалось открыть файл журнала: " + filename_);
}

void FileLogger::log(const LogEvent& event) {
    write(formatter_->format(event));
}

void FileLogger::write(const std::string& formatted_line) {
    file_ << formatted_line << '\n' << std::flush;
    if (!file_)
        throw std::runtime_error("Ошибка записи файла журнала: " + filename_);
}

void FileLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter)
        throw std::invalid_argument("Форматтер не может быть пустым");
    formatter_ = std::move(formatter);
}

LoggingProxy::LoggingProxy(std::unique_ptr<ILogger> logger,
                           std::unique_ptr<ILogFormatter> formatter)
    : currentLogger_(std::move(logger)), formatter_(std::move(formatter)) {
    if (!currentLogger_)
        throw std::invalid_argument("LoggingProxy требует логгер");
    if (!formatter_)
        throw std::invalid_argument("LoggingProxy требует форматтер");
}

void LoggingProxy::log(const LogEvent& event) {
    currentLogger_->write(formatter_->format(event));
}

void LoggingProxy::write(const std::string& formatted_line) {
    currentLogger_->write(formatted_line);
}

void LoggingProxy::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter)
        throw std::invalid_argument("Форматтер не может быть пустым");
    formatter_ = std::move(formatter);
}

void LoggingProxy::setLogger(std::unique_ptr<ILogger> logger) {
    if (!logger)
        throw std::invalid_argument("Логгер не может быть пустым");
    currentLogger_ = std::move(logger);
}

void LoggingProxy::setLoggerFromString(const std::string& type,
                                       const std::string& filename) {
    const std::string key = lower_copy(type);

    if (key == "console") {
        setLogger(std::make_unique<ConsoleLogger>(std::make_unique<TextFormatter>()));
        return;
    }
    if (key == "null") {
        setLogger(std::make_unique<NullLogger>());
        return;
    }
    if (key == "file") {
        if (filename.empty())
            throw std::invalid_argument("Для file-логгера нужно имя файла");
        setLogger(std::make_unique<FileLogger>(filename, std::make_unique<TextFormatter>()));
        return;
    }
    throw std::invalid_argument("Неизвестный логгер: " + type);
}

void LoggingProxy::setFormatterFromString(const std::string& type) {
    setFormatter(create_formatter(type));
}

std::string LoggingProxy::name() const {
    return logger_name() + "/" + formatter_name();
}

std::string LoggingProxy::logger_name() const {
    return currentLogger_ ? currentLogger_->name() : "none";
}

std::string LoggingProxy::formatter_name() const {
    return formatter_ ? formatter_->name() : "none";
}

void log_safely(const std::shared_ptr<ILogger>& logger, LogEvent event) noexcept {
    if (!logger)
        return;

    try {
        logger->log(event);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "logging error: %s\n", error.what());
    } catch (...) {
        std::fprintf(stderr, "logging error: unknown\n");
    }
}
