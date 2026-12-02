#pragma once

#include <ArduinoJson.h>

// Small JSON files written through PersistableStoreBase's .tmp/.bak publish,
// so a power cut leaves either the old or the new copy. Loading streams from
// the SD card, so the file size is not limited by a read buffer.
namespace jsonfile {

enum class LoadResult { Missing, Ok, Failed };

LoadResult load(const char* path, JsonDocument& doc);
bool save(const char* path, const JsonDocument& doc);

}  // namespace jsonfile
