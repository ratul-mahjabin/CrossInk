#include "TodoStore.h"

#include <ArduinoJson.h>

#include <algorithm>

namespace {
constexpr char TODO_PATH[] = "/.crosspoint/todo.json";
}  // namespace

jsonfile::LoadResult TodoStore::load() {
  JsonDocument doc;
  const auto result = jsonfile::load(TODO_PATH, doc);
  if (result != jsonfile::LoadResult::Ok) return result;

  lists.clear();
  JsonArrayConst listArr = doc["lists"].as<JsonArrayConst>();
  lists.reserve(std::min(listArr.size(), MAX_LISTS));
  // Saved oldest first: past the limit, keep the newest lists.
  size_t skip = listArr.size() > MAX_LISTS ? listArr.size() - MAX_LISTS : 0;
  for (JsonObjectConst obj : listArr) {
    if (skip > 0) {
      skip--;
      continue;
    }
    TodoList list;
    list.day = obj["d"] | 0u;
    JsonArrayConst itemArr = obj["items"].as<JsonArrayConst>();
    list.items.reserve(std::min(itemArr.size(), MAX_ITEMS));
    for (JsonObjectConst itemObj : itemArr) {
      if (list.items.size() >= MAX_ITEMS) break;
      TodoItem item;
      item.text = itemObj["t"] | "";
      if (item.text.size() > MAX_TEXT) item.text.resize(MAX_TEXT);
      item.done = itemObj["x"] | false;
      list.items.push_back(std::move(item));
    }
    lists.push_back(std::move(list));
  }
  std::sort(lists.begin(), lists.end(), [](const TodoList& a, const TodoList& b) { return a.day < b.day; });
  return jsonfile::LoadResult::Ok;
}

void TodoStore::prune(const uint32_t keepDay) {
  lists.erase(std::remove_if(lists.begin(), lists.end(), [](const TodoList& list) { return list.items.empty(); }),
              lists.end());
  // Lists are sorted by day, so the first removable entries are the oldest dated lists.
  for (auto it = lists.begin(); lists.size() > MAX_LISTS && it != lists.end();) {
    if (it->day == 0 || it->day == keepDay) {
      ++it;
    } else {
      it = lists.erase(it);
    }
  }
}

bool TodoStore::save() const {
  JsonDocument doc;
  doc["v"] = 1;
  JsonArray listArr = doc["lists"].to<JsonArray>();
  for (const auto& list : lists) {
    if (list.items.empty()) continue;
    JsonObject obj = listArr.add<JsonObject>();
    obj["d"] = list.day;
    JsonArray itemArr = obj["items"].to<JsonArray>();
    for (const auto& item : list.items) {
      JsonObject itemObj = itemArr.add<JsonObject>();
      itemObj["t"] = item.text.c_str();
      if (item.done) itemObj["x"] = true;
    }
  }

  return jsonfile::save(TODO_PATH, doc);
}

const TodoList* TodoStore::find(const uint32_t day) const {
  const auto it = std::find_if(lists.begin(), lists.end(), [day](const TodoList& list) { return list.day == day; });
  return it != lists.end() ? &*it : nullptr;
}

TodoList& TodoStore::getOrCreate(const uint32_t day) {
  auto it = std::lower_bound(lists.begin(), lists.end(), day,
                             [](const TodoList& list, const uint32_t key) { return list.day < key; });
  if (it == lists.end() || it->day != day) {
    it = lists.insert(it, TodoList{});
    it->day = day;
  }
  return *it;
}
