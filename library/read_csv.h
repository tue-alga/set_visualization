#pragma once

#include <filesystem>

#include "set_system.h"
#include "text_object.h"

namespace cartocrow::set_visualization {
SetSystem<TextObject, TextObject> readSetSystemCSV(const std::filesystem::path& path);
}