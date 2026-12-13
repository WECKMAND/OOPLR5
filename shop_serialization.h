#pragma once

#include "shop_memento.h"

#include <iosfwd>
#include <string>

// проверка формата файла - сигнатура, версия, контрольная сумма
class FileValidator {
public:
    static bool validate(const std::string& filename);
    static void check(const std::string& filename);

    static bool validateSignature(std::istream& in);
    static bool validateVersion(std::istream& in);
    static bool validateChecksum(std::istream& in);

    static constexpr const char* signature = "SHOP_SAVE_V1";
    static constexpr int format_version = 1;
};

class ShopSaver {
public:
    void save(const ShopMemento& memento, const std::string& filename) const;
};

class ShopLoader {
public:
    ShopMemento load(const std::string& filename) const;
};
