#pragma once

#include <filesystem>

#include "set_system.h"
#include "text_object.h"
#include "image_object.h"

namespace cartocrow::set_visualization {
SetSystem<DrawableObject, TextObject> readSetSystemCSV(const std::filesystem::path& path);
SetSystem<DrawableObject, TextObject> readSetSystemCSVImages(const std::filesystem::path& path);

// Copy of ss with, for each set, an extra SetLabelObject element with the set's name that belongs only to that set.
SetSystem<DrawableObject, TextObject> withSetLabels(const SetSystem<DrawableObject, TextObject>& ss);
}