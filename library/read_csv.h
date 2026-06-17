#pragma once

#include <filesystem>

#include "set_system.h"
#include "text_object.h"
#include "image_object.h"

namespace cartocrow::set_visualization {
SetSystem<TextObject, TextObject> readSetSystemCSV(const std::filesystem::path& path);
SetSystem<Base64ImageObject, TextObject> readSetSystemCSVImages(const std::filesystem::path& path);
}