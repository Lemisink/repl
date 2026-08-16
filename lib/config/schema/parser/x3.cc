#include "x3.h"

#include "common/parser.h"
#include "config/schema/builder.h"
#include "config/schema/parser/grammar.h"

#include <boost/spirit/home/x3.hpp>

#include <functional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace x3 = boost::spirit::x3;

namespace {

std::string format_diagnostic(std::string diagnostic) {
  while (!diagnostic.empty() && diagnostic.back() == '\n') {
    diagnostic.pop_back();
  }

  const std::size_t first_line_end = diagnostic.find('\n');
  if (first_line_end == std::string::npos) {
    return diagnostic;
  }

  const std::size_t second_line_begin = first_line_end + 1;
  const std::size_t second_line_end = diagnostic.find('\n', second_line_begin);
  const std::string first_line = diagnostic.substr(0, first_line_end);
  const std::string second_line = diagnostic.substr(second_line_begin, second_line_end - second_line_begin);

  constexpr std::string_view error_prefix = "Error: ";
  if (!first_line.starts_with("In line ") || !second_line.starts_with(error_prefix)) {
    return diagnostic;
  }

  std::string summary = first_line;
  if (!summary.empty() && summary.back() == ':') {
    summary.pop_back();
  }
  summary += ": ";
  summary += second_line.substr(error_prefix.size());

  if (second_line_end == std::string::npos) {
    return summary;
  }

  return summary + '\n' + diagnostic.substr(second_line_end + 1);
}

} // namespace

Schema ct::schema::parser::parse_schema_x3(std::string_view input, std::set<std::string> known_types) {
  Schema parsed_schema;
  std::ostringstream errors;
  bool ok = false;

  try {
    ct::parser::Iterator first(input.begin());
    ct::parser::Iterator last(input.end());

    x3::error_handler<ct::parser::Iterator> error_handler(first, last, errors);
    SchemaBuilder builder(std::move(known_types), error_handler);

    const auto parser_with_context =
        x3::with<builder_tag>(std::ref(builder))[x3::with<x3::error_handler_tag>(std::ref(error_handler))[schema]];

    ok = x3::phrase_parse(first, last, parser_with_context, x3::space, parsed_schema);
  } catch (const std::exception&) {
    if (!errors.str().empty()) {
      throw std::runtime_error(format_diagnostic(errors.str()));
    }
    throw;
  }

  if (!ok) {
    if (!errors.str().empty()) {
      throw std::runtime_error(format_diagnostic(errors.str()));
    }
    throw std::runtime_error("Failed to parse schema");
  }

  return parsed_schema;
}
