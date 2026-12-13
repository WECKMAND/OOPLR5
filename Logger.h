#pragma once
#include <functional>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

//источники
enum class LogSource { Order, Delivery, Discount, Manager };

inline std::string to_string(LogSource source) {
    switch (source) {
    case LogSource::Order:    return "ORDER";
    case LogSource::Delivery: return "DELIVERY";
    case LogSource::Discount: return "DISCOUNT";
    case LogSource::Manager:  return "MANAGER";
    }
    return "UNKNOWN";
}

// вывод числа без нулей на конце
inline std::string format_number(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << value;

    std::string text = out.str();
    const auto dot = text.find('.');
    if (dot != std::string::npos) {
        text.erase(text.find_last_not_of('0') + 1);
        if (!text.empty() && text.back() == '.') text.pop_back();
    }
    return text;
}

class Logger {
public:
    using Sink = std::function<void(const std::string&)>;

    static Logger& instance();

    void set_sink(Sink sink);
    void set_enabled(bool enabled);
    bool is_enabled() const { return enabled_; }

    void log(LogSource source, const std::string& message);

    const std::vector<std::string>& history() const { return history_; }
    void clear();

private:
    Logger();

    std::string format(LogSource source, const std::string& message) const;

    bool enabled_ = true;
    Sink sink_;
    std::vector<std::string> history_;
};
