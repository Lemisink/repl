#pragma once

#include "config/resolver.h"
#include "request/parser/parser.h"

#include <replxx.hxx>
#include <string>

namespace ct::request::interactive {

class ReplxxCallbacks {
  RequestParser& _parser;
  const TypeResolver& _resolver;

  static replxx::Replxx::Color color_of(parser::TokenKind kind);

  void highlight(const std::string& input, replxx::Replxx::colors_t& colors) const;
  replxx::Replxx::completions_t complete(const std::string& input, int& context_len) const;
  replxx::Replxx::hints_t hint(const std::string& input, int& context_len, replxx::Replxx::Color& color) const;

public:
  ReplxxCallbacks(RequestParser& parser, const TypeResolver& resolver);

  void install(replxx::Replxx& replxx) const;
};

} // namespace ct::request::interactive
