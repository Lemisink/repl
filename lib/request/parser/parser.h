#pragma once

#include "config/resolver.h"
#include "request/parser/x3.h"
#include "request/types.h"

#include <string_view>
#include <vector>

namespace ct::request {

class RequestParser {
  const ct::TypeResolver& _resolver;

public:
  explicit RequestParser(const ct::TypeResolver& resolver);

  Call parse_call(std::string_view input);
  std::vector<parser::Token> parse_tokens(std::string_view input);
  parser::CompletionScope parse_completion_scope(std::string_view input);
};

} // namespace ct::request
