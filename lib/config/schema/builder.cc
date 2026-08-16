#include "builder.h"

#include <boost/hash2/xxhash.hpp>

#include <cstdint>
#include <stdexcept>
#include <utility>

using namespace ct::schema;

namespace {

std::uint32_t function_hash(const std::string& name) {
  boost::hash2::xxhash_32 hash;
  hash.update(name.data(), name.size());
  return hash.result();
}

} // namespace

SchemaBuilder::SchemaBuilder(std::set<std::string> known_types, ErrorHandler& error_handler)
    : _types(std::move(known_types))
    , _error_handler(error_handler) {}

void SchemaBuilder::error_handler(const boost::spirit::x3::position_tagged& where, const std::string& message) {
  _error_handler(where, "Error: " + message);
  throw std::runtime_error(message);
}

void SchemaBuilder::add_type(const Struct& struct_, Schema& schema) {
  if (_types.contains(struct_.name)) {
    error_handler(struct_, "Type already exists " + struct_.name);
  }

  if (_function_names.contains(struct_.name)) {
    error_handler(struct_, "Same name for function and type " + struct_.name);
  }
  std::set<std::string> field_names;
  for (const auto& field : struct_.fields) {
    if (!_types.contains(field.type)) {
      error_handler(field, "Unknown type " + field.type);
    }
    if (!field_names.insert(field.name).second) {
      error_handler(field, "Duplicate struct field " + field.name);
    }
  }

  _types.insert(struct_.name);
  try {
    schema.structs.push_back(struct_);
  } catch (...) {
    _types.erase(struct_.name);
    throw;
  }
}

void SchemaBuilder::add_function(const Function& function, Schema& schema) {
  if (!_types.contains(function.return_type)) {
    error_handler(function, "Unknown return type " + function.return_type);
  }
  if (_types.contains(function.name)) {
    error_handler(function, "Same name for function and type " + function.name);
  }
  if (!_function_names.insert(function.name).second) {
    error_handler(function, "Duplicate function name " + function.name);
  }
  const std::uint32_t hash = function_hash(function.name);
  if (!_function_hashes.insert(hash).second) {
    error_handler(function, "Function name hash collision " + function.name);
  }

  std::set<std::string> arg_names;
  for (const auto& arg : function.arguments) {
    if (!_types.contains(arg.type)) {
      error_handler(arg, "Unknown argument type " + arg.type);
    }
    if (!arg_names.insert(arg.name).second) {
      error_handler(arg, "Duplicate function argument " + arg.name);
    }
  }

  try {
    schema.functions.push_back(function);
  } catch (...) {
    _function_names.erase(function.name);
    _function_hashes.erase(hash);
    throw;
  }
}
