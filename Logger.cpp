#include "Logger.h"

#include <iostream>
#include <utility>

Logger::Logger() {
    sink_ = [](const std::string& line) { std::cout << line << "\n"; };
}

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

void Logger::set_sink(Sink sink) {
    sink_ = std::move(sink);
}

void Logger::set_enabled(bool enabled) {
    enabled_ = enabled;
}

std::string Logger::format(LogSource source, const std::string& message) const {
    return "[" + to_string(source) + "] " + message;
}

void Logger::log(LogSource source, const std::string& message) {
    if (!enabled_) return;

    const std::string line = format(source, message);
    history_.push_back(line);
    if (sink_) sink_(line);
}

void Logger::clear() {
    history_.clear();
}
