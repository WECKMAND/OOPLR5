#pragma once

#include <iosfwd>

//цикл ввод -> цепочка обработчиков -> команда -> Application
int run_cli(std::istream& in, std::ostream& out);
