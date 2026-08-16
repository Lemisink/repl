#pragma once

#include "types.h"

#include <set>
#include <string>
#include <string_view>

namespace ct::schema {

class SchemaParser {
  Schema _schema;

public:
  SchemaParser(std::string_view input, std::set<std::string> known_types);
  const Schema& get_schema() const noexcept;

  const Struct* find_struct(std::string_view name) const noexcept;
  const Function* find_function(std::string_view name) const noexcept;
};

} // namespace ct::schema
