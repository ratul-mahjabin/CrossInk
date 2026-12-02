#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "util/JsonFile.h"

// To-do lists, one per local date (YYYYMMDD; 0 = undated), in /.crosspoint/todo.json.
// Only the To-Do screens hold a store, and only while they are open.
struct TodoItem {
  std::string text;
  bool done = false;
};

struct TodoList {
  uint32_t day = 0;
  std::vector<TodoItem> items;
};

struct TodoStore {
  // Sized so a full store stays a few tens of KB in internal RAM.
  static constexpr size_t MAX_LISTS = 30;
  static constexpr size_t MAX_ITEMS = 15;
  static constexpr size_t MAX_TEXT = 80;

  std::vector<TodoList> lists;  // ascending by day

  jsonfile::LoadResult load();
  bool save() const;
  // Drops empty lists and, past MAX_LISTS, the oldest dated ones. The undated
  // list and keepDay are never dropped.
  void prune(uint32_t keepDay);
  const TodoList* find(uint32_t day) const;
  TodoList& getOrCreate(uint32_t day);
};
