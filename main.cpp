#include "cli.h"
#include "demo.h"
#include "shop_demo.h"

#include <iostream>
#include <string>

#if defined(_WIN32)
// Windows.h объявляет макросы min/max, из-за которых std::numeric_limits<...>::max()
// в delivery.h превращается в вызов макроса. NOMINMAX это отключает.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

void print_usage(std::ostream& out) {
    out << "Использование:\n"
        << "  shop                   интерактивный режим (по умолчанию)\n"
        << "  shop --cli             то же самое\n"
        << "  shop --save-demo       пять сценариев сохранения/загрузки\n"
        << "  shop --demo            прежняя демонстрация склада и заказов\n"
        << "  shop --help            эта справка\n";
}

}  // namespace

int main(int argc, char** argv) {
#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    const std::string mode = argc > 1 ? argv[1] : "--cli";

    if (mode == "--demo" || mode == "demo") {
        return run_demo();
    }
    if (mode == "--save-demo" || mode == "save-demo") {
        return run_shop_demo();
    }
    if (mode == "--help" || mode == "-h" || mode == "help") {
        print_usage(std::cout);
        return 0;
    }
    if (mode == "--cli" || mode == "cli") {
        return run_cli(std::cin, std::cout);
    }

    std::cerr << "Неизвестный режим: " << mode << "\n";
    print_usage(std::cerr);
    return 1;
}
