#pragma once

#include "config/resolver.h"
#include "request/types.h"

#include <cstddef>
#include <string_view>
#include <variant>
#include <vector>

namespace ct::request::parser {

struct SourceRange {
  std::size_t begin = 0;
  std::size_t end = 0;
};

enum class TokenKind {
  Function,
  Field,
  Type,
  String,
  Raw,
  Punctuation,
};

struct Token {
  TokenKind kind;
  SourceRange range;
};

struct CompletionSlot {
  const Filed* field = nullptr;
  bool filled = false;
};

struct CompletionScope {
  using Owner = std::variant<const Function*, const Struct*>;

  bool exists = false;
  std::size_t parsed_end = 0;
  std::size_t current_token_begin = 0;
  Owner owner;
  std::vector<CompletionSlot> slots;
};

Call parse_call_x3(std::string_view input, const ct::TypeResolver& resolver);
std::vector<Token> parse_tokens_x3(std::string_view input, const ct::TypeResolver& resolver);
CompletionScope parse_completion_scope_x3(std::string_view input, const ct::TypeResolver& resolver);

} // namespace ct::request::parser
