#include "shop_demo.h"

#include "Logger.h"
#include "application.h"
#include "command_chain.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

void section(const std::string& title) {
    std::cout << "\n=== " << title << " ===\n";
}

void run(Application& app, CommandChain& chain, const std::string& line) {
    std::cout << "> " << line << "\n";
    app.log_user_action(line);

    try {
        auto command = chain.parse(line);
        if (command)
            app.execute(std::move(command));
    } catch (const std::exception& error) {
        app.log_error(error.what());
        std::cout << "Ошибка: " << error.what() << "\n";
    }
}

bool corrupt_file(const std::string& source, const std::string& target) {
    std::ifstream in(source, std::ios::binary);
    if (!in) {
        std::cout << "Не удалось открыть " << source << "\n";
        return false;
    }

    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
    if (bytes.size() < 40) {
        std::cout << "Файл слишком мал для повреждения\n";
        return false;
    }

    bytes[bytes.size() - 5] ^= 0xFF;

    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::cout << "Не удалось создать " << target << "\n";
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

}  // namespace

int run_shop_demo() {
    Logger::instance().set_enabled(false);

    Application app;
    app.create_warehouse(20);
    CommandChain chain(app, std::cout);

    section("Сценарий 1. Сохранение текущего состояния");
    run(app, chain, "add product Smartphone \"iPhone 15\" 100000 5");
    run(app, chain, "create order \"Иван\" 1 courier");
    run(app, chain, "save shop1.sav");

    section("Сценарий 2. Загрузка сохранённого состояния");
    run(app, chain, "load shop1.sav");
    run(app, chain, "show products");
    run(app, chain, "show orders");

    section("Сценарий 3. Загрузка повреждённого файла");
    corrupt_file("shop1.sav", "corrupt.sav");
    run(app, chain, "load corrupt.sav");
    run(app, chain, "show statistics");

    section("Сценарий 4. Сохранение во время активной работы");
    run(app, chain, "save mid.sav");
    run(app, chain, "change price 1 90000");
    run(app, chain, "load mid.sav");
    run(app, chain, "show products");

    section("Сценарий 5. Сохранение и восстановление активной скидки");
    run(app, chain, "activate discount percent 10");
    run(app, chain, "save promo.sav");
    run(app, chain, "load promo.sav");
    run(app, chain, "show statistics");

    std::remove("shop1.sav");
    std::remove("mid.sav");
    std::remove("promo.sav");
    std::remove("corrupt.sav");

    std::cout << "\nДемонстрация сохранения/загрузки завершена.\n";
    return 0;
}
