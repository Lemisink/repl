#pragma once

#include "config/schema/types.h"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace ct::request {

struct Value;

struct RawValue {
  std::string value;
  bool quoted = false;
};

struct IntegerValue {
  std::uint64_t value;
};

struct StringValue {
  std::string value;
};

struct StructValue {
  std::vector<Value> fields;
};

struct Value {
  const Filed* schema_field = nullptr;
  std::variant<IntegerValue, StringValue, StructValue, RawValue> data;
};

struct Call {
  const Function* function = nullptr;
  std::vector<Value> arguments;
};

} // namespace ct::request
