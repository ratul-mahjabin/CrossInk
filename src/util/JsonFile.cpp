#include "JsonFile.h"

#include <HalStorage.h>
#include <JsonFileReader.h>
#include <Logging.h>
#include <PersistableStore.h>

namespace jsonfile {

LoadResult load(const char* path, JsonDocument& doc) {
  // Restores path.bak when a save was cut short after the old copy moved aside.
  if (!PersistableStoreBase::recoverAtomicFile(path)) return LoadResult::Failed;
  if (!Storage.exists(path)) return LoadResult::Missing;

  HalFile file;
  if (!Storage.openFileForRead("JSON", path, file)) {
    LOG_ERR("JSON", "Failed to open %s", path);
    return LoadResult::Failed;
  }
  serialization::JsonFileReader reader(file);
  const DeserializationError error = deserializeJson(doc, reader);
  file.close();
  if (error || reader.failed()) {
    LOG_ERR("JSON", "Failed to parse %s: %s", path, error ? error.c_str() : "read error");
    return LoadResult::Failed;
  }
  return LoadResult::Ok;
}

bool save(const char* path, const JsonDocument& doc) { return PersistableStoreBase::writeDocToFileAtomic(path, doc); }

}  // namespace jsonfile
