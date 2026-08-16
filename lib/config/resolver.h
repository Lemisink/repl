#pragma once

#include "config/schema/schema.h"
#include "config/type_config.h"

#include <string_view>
#include <variant>
#include <vector>

namespace ct {

class TypeResolver {
  const types::TypeConfig& _config;
  const schema::SchemaParser& _schema;

public:
  using ResolvedType = std::variant<const TypeRule*, const Struct*>;

  TypeResolver(const types::TypeConfig& config, const schema::SchemaParser& schema);

  ResolvedType resolve_type(std::string_view type) const;
  ResolvedType resolve(std::string_view type) const;

  const TypeRule* find_primitive(std::string_view type) const;
  const TypeRule& primitive_type(std::string_view type) const;

  const Struct* find_struct(std::string_view type) const;
  const Struct& struct_type(std::string_view type) const;

  const Function* find_function(std::string_view name) const;
  const Function& function(std::string_view name) const;
  const std::vector<Function>& functions() const;

  const Filed* find_argument(const Function& function, std::string_view name) const;
  const Filed& argument(const Function& function, std::string_view name) const;
  const Filed& argument(std::string_view function_name, std::string_view argument_name) const;

  const Filed* find_field(const Struct& struct_, std::string_view name) const;
  const Filed& field(const Struct& struct_, std::string_view name) const;
  const Filed& field(std::string_view struct_name, std::string_view field_name) const;

  ResolvedType resolve_argument_type(const Function& function, std::string_view name) const;
  ResolvedType resolve_argument_type(std::string_view function_name, std::string_view argument_name) const;
  ResolvedType resolve_field_type(const Struct& struct_, std::string_view name) const;
  ResolvedType resolve_field_type(std::string_view struct_name, std::string_view field_name) const;

  bool is_primitive(std::string_view type) const;
  bool is_struct(std::string_view type) const;
};

} // namespace ct
