#pragma once

#include <boost/spirit/home/support/iterators/line_pos_iterator.hpp>
#include <boost/spirit/home/x3.hpp>
#include <boost/spirit/home/x3/support/utility/error_reporting.hpp>

#include <functional>
#include <iostream>
#include <ostream>
#include <string>
#include <string_view>

namespace ct::parser {

namespace x3 = boost::spirit::x3;

using BaseIterator = std::string_view::const_iterator;
using Iterator = boost::spirit::line_pos_iterator<BaseIterator>;

struct ParserErrorHandler {
  template <typename Iterator, typename Exception, typename Context>
  x3::error_handler_result
  on_error(Iterator&, const Iterator&, const Exception& exception, const Context& context) const {
    auto& handler = x3::get<x3::error_handler_tag>(context).get();
    const auto position = x3::where(exception);

    handler(position, "Error: expected " + x3::which(exception));

    return x3::error_handler_result::fail;
  }
};

struct AnnotatePosition {
  template <typename Iterator, typename Ast, typename Context>
  void on_success(const Iterator& first, const Iterator& last, Ast& ast, const Context& context) const {
    auto& handler = x3::get<x3::error_handler_tag>(context).get();
    handler.tag(ast, first, last);
  }
};

inline const auto ident_start = x3::alpha | x3::char_('_');
inline const auto ident_char = x3::alnum | x3::char_('_');
inline const auto word_def = x3::lexeme[ident_start > *ident_char];

template <typename BuilderTag, typename Builder, typename Parser, typename Attribute>
bool parse_with_error_handler(
    std::string_view input,
    Builder& builder,
    const Parser& parser,
    Attribute& attribute,
    std::ostream& errors = std::cerr
) {
  Iterator first(input.begin());
  Iterator last(input.end());

  x3::error_handler<Iterator> error_handler(first, last, errors);
  const auto parser_with_context =
      x3::with<BuilderTag>(std::ref(builder))[x3::with<x3::error_handler_tag>(std::ref(error_handler))[parser]];

  return x3::phrase_parse(first, last, parser_with_context, x3::space, attribute);
}

template <typename BuilderTag, typename Builder, typename Parser>
bool parse_with_error_handler(
    std::string_view input,
    Builder& builder,
    const Parser& parser,
    std::ostream& errors = std::cerr
) {
  Iterator first(input.begin());
  Iterator last(input.end());

  x3::error_handler<Iterator> error_handler(first, last, errors);
  const auto parser_with_context =
      x3::with<BuilderTag>(std::ref(builder))[x3::with<x3::error_handler_tag>(std::ref(error_handler))[parser]];

  return x3::phrase_parse(first, last, parser_with_context, x3::space);
}

} // namespace ct::parser
