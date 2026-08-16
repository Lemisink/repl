#include "config/resolver.h"

#include <stdexcept>
#include <string>

namespace ct {

TypeResolver::TypeResolver(const types::TypeConfig& config, const schema::SchemaParser& schema)
    : _config(config)
    , _schema(schema) {}

TypeResolver::ResolvedType TypeResolver::resolve_type(std::string_view type) const {
  const std::string name(type);

  if (const TypeRule* rule = find_primitive(type)) {
    return rule;
  }

  if (const Struct* struct_ = find_struct(type)) {
    return struct_;
  }

  throw std::runtime_error("Unknown type: " + name);
}

TypeResolver::ResolvedType TypeResolver::resolve(std::string_view type) const {
  return resolve_type(type);
}

const TypeRule* TypeResolver::find_primitive(std::string_view type) const {
  const std::string name(type);
  if (!_config.contains(name)) {
    return nullptr;
  }

  return &_config.type(name);
}

const TypeRule& TypeResolver::primitive_type(std::string_view type) const {
  if (const TypeRule* rule = find_primitive(type)) {
    return *rule;
  }

  throw std::runtime_error("Unknown primitive type: " + std::string(type));
}

const Struct* TypeResolver::find_struct(std::string_view type) const {
  return _schema.find_struct(type);
}

const Struct& TypeResolver::struct_type(std::string_view type) const {
  if (const Struct* struct_ = find_struct(type)) {
    return *struct_;
  }

  throw std::runtime_error("Unknown struct type: " + std::string(type));
}

const Function* TypeResolver::find_function(std::string_view name) const {
  return _schema.find_function(name);
}

const Function& TypeResolver::function(std::string_view name) const {
  if (const Function* function = find_function(name)) {
    return *function;
  }

  throw std::runtime_error("Unknown function: " + std::string(name));
}

const std::vector<Function>& TypeResolver::functions() const {
  return _schema.get_schema().functions;
}

const Filed* TypeResolver::find_argument(const Function& function, std::string_view name) const {
  for (const Filed& argument : function.arguments) {
    if (argument.name == name) {
      return &argument;
    }
  }

  return nullptr;
}

const Filed& TypeResolver::argument(const Function& function, std::string_view name) const {
  if (const Filed* argument = find_argument(function, name)) {
    return *argument;
  }

  throw std::runtime_error("Unknown argument: " + std::string(name) + " in function " + function.name);
}

const Filed& TypeResolver::argument(std::string_view function_name, std::string_view argument_name) const {
  return argument(function(function_name), argument_name);
}

const Filed* TypeResolver::find_field(const Struct& struct_, std::string_view name) const {
  for (const Filed& field : struct_.fields) {
    if (field.name == name) {
      return &field;
    }
  }

  return nullptr;
}

const Filed& TypeResolver::field(const Struct& struct_, std::string_view name) const {
  if (const Filed* field = find_field(struct_, name)) {
    return *field;
  }

  throw std::runtime_error("Unknown field: " + std::string(name) + " in struct " + struct_.name);
}

const Filed& TypeResolver::field(std::string_view struct_name, std::string_view field_name) const {
  return field(struct_type(struct_name), field_name);
}

TypeResolver::ResolvedType TypeResolver::resolve_argument_type(const Function& function, std::string_view name) const {
  return resolve_type(argument(function, name).type);
}

TypeResolver::ResolvedType
TypeResolver::resolve_argument_type(std::string_view function_name, std::string_view argument_name) const {
  return resolve_argument_type(function(function_name), argument_name);
}

TypeResolver::ResolvedType TypeResolver::resolve_field_type(const Struct& struct_, std::string_view name) const {
  return resolve_type(field(struct_, name).type);
}

TypeResolver::ResolvedType
TypeResolver::resolve_field_type(std::string_view struct_name, std::string_view field_name) const {
  return resolve_field_type(struct_type(struct_name), field_name);
}

bool TypeResolver::is_primitive(std::string_view type) const {
  return find_primitive(type) != nullptr;
}

bool TypeResolver::is_struct(std::string_view type) const {
  return find_struct(type) != nullptr;
}

} // namespace ct
