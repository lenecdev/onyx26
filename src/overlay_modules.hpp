#pragma once
#include "modules/module_manager.hpp"
#include <functional>

namespace onyx {



void with_modules(const std::function<void(ModuleManager&)>& action);
}
