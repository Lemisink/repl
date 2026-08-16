#pragma once

#include "common/parser.h"
#include "types.h"

#include <cstdint>
#include <set>
#include <string>

namespace ct::schema {

class SchemaBuilder {
  using ErrorHandler = boost::spirit::x3::error_handler<ct::parser::Iterator>;

  std::set<std::string> _types;
  std::set<std::string> _function_names;
  std::set<std::uint32_t> _function_hashes;
  ErrorHandler& _error_handler;

private:
  void error_handler(const boost::spirit::x3::position_tagged& where, const std::string& message);

public:
  SchemaBuilder(std::set<std::string> known_types, ErrorHandler& error_handler);
  void add_type(const Struct& struct_, Schema& schema);
  void add_function(const Function& function, Schema& schema);
};

} // namespace ct::schema
