#include "parser.h"

#include "request/parser/x3.h"

using namespace ct::request;

RequestParser::RequestParser(const ct::TypeResolver& resolver)
    : _resolver(resolver) {}

Call RequestParser::parse_call(std::string_view input) {
  return parser::parse_call_x3(input, _resolver);
}

std::vector<parser::Token> RequestParser::parse_tokens(std::string_view input) {
  return parser::parse_tokens_x3(input, _resolver);
}

parser::CompletionScope RequestParser::parse_completion_scope(std::string_view input) {
  return parser::parse_completion_scope_x3(input, _resolver);
}
