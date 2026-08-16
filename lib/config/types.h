#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <variant>

struct IntegerRule {
  bool signed_;
  std::uint32_t bits;
  std::string byte_order;
};

struct StringRule {
  std::string encoding;
};

using TypeRule = std::variant<IntegerRule, StringRule>;

struct TypesConfigFile {
  int version;
  std::map<std::string, TypeRule> types;
};
