#pragma once

#include "types.h"

#include <map>
#include <set>
#include <string>
#include <string_view>

namespace ct::types {

class TypeConfig {
  std::map<std::string, TypeRule> _types;

  template <typename T>
  struct validate;

  std::string read(const std::string& path);

public:
  void load(std::string_view path);

  std::set<std::string> names() const;

  bool contains(const std::string& name) const;

  const TypeRule& type(const std::string& name) const {
    return _types.at(name);
  }

  template <typename T>
  const T& type(const std::string& name) const {
    return std::get<T>(type(name));
  }
};

} // namespace ct::types
