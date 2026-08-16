#include "schema.h"

#include "config/schema/parser/x3.h"

#include <string>
#include <string_view>
#include <utility>

using namespace ct::schema;

SchemaParser::SchemaParser(std::string_view input, std::set<std::string> known_types)
    : _schema(parser::parse_schema_x3(input, std::move(known_types))) {}

const Schema& SchemaParser::get_schema() const noexcept {
  return _schema;
}

const Struct* SchemaParser::find_struct(std::string_view name) const noexcept {
  for (const auto& struct_ : _schema.structs) {
    if (struct_.name == name) {
      return &struct_;
    }
  }

  return nullptr;
}

const Function* SchemaParser::find_function(std::string_view name) const noexcept {
  for (const auto& function : _schema.functions) {
    if (function.name == name) {
      return &function;
    }
  }

  return nullptr;
}
