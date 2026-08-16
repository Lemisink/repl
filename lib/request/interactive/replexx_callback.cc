#include "replexx_callback.h"

#include "common/overloaded.h"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::request::interactive {

ReplxxCallbacks::ReplxxCallbacks(RequestParser& parser, const TypeResolver& resolver)
    : _parser(parser)
    , _resolver(resolver) {}

replxx::Replxx::Color ReplxxCallbacks::color_of(parser::TokenKind kind) {
  using Color = replxx::Replxx::Color;

  switch (kind) {
  case parser::TokenKind::Function:
    return Color::BRIGHTGREEN;
  case parser::TokenKind::Field:
    return Color::BRIGHTBLUE;
  case parser::TokenKind::Type:
    return Color::BRIGHTMAGENTA;
  case parser::TokenKind::String:
    return Color::YELLOW;
  case parser::TokenKind::Raw:
    return Color::BRIGHTCYAN;
  case parser::TokenKind::Punctuation:
    return Color::GRAY;
  }

  return Color::DEFAULT;
}

void ReplxxCallbacks::highlight(const std::string& input, replxx::Replxx::colors_t& colors) const {
  using Color = replxx::Replxx::Color;

  colors.assign(input.size(), Color::DEFAULT);

  std::size_t parsed = 0;
  for (const auto& token : _parser.parse_tokens(input)) {
    const auto end = std::min(token.range.end, colors.size());
    parsed = std::max(parsed, end);

    for (std::size_t i = token.range.begin; i < end; ++i) {
      colors[i] = color_of(token.kind);
    }
  }

  for (std::size_t i = parsed; i < colors.size(); ++i) {
    colors[i] = Color::RED;
  }
}

namespace {

replxx::Replxx::completions_t complete_names(
    const std::string& input,
    std::size_t begin,
    int& context_len,
    std::vector<std::pair<std::string_view, std::vector<char>>> candidates,
    const std::vector<char>& suffixes
) {
  replxx::Replxx::completions_t result;

  std::size_t i = begin;
  while (i < input.size() && input[i] == ' ') {
    ++i;
  }

  std::size_t name_end = i;
  while (name_end < input.size() && input[name_end] != ' ' &&
         std::find(suffixes.begin(), suffixes.end(), input[name_end]) == suffixes.end()) {
    ++name_end;
  }

  std::size_t tail = name_end;
  while (tail < input.size() && input[tail] == ' ') {
    ++tail;
  }

  if (tail != input.size()) {
    return result;
  }

  const std::string_view prefix(input.data() + i, name_end - i);
  std::erase_if(candidates, [&](const auto& candidate) {
    return candidate.first.size() < prefix.size() || candidate.first.compare(0, prefix.size(), prefix) != 0;
  });

  for (const auto& candidate : candidates) {
    std::string next(candidate.first);
    for (char suffix : candidate.second) {
      next += " ";
      next += suffix;
    }
    result.emplace_back(next);
  }

  context_len = static_cast<int>(input.size() - i);
  return result;
}

} // namespace

replxx::Replxx::completions_t ReplxxCallbacks::complete(const std::string& input, int& context_len) const {
  const auto scope = _parser.parse_completion_scope(input);

  if (scope.parsed_end != input.size()) {
    return {};
  }

  std::vector<std::pair<std::string_view, std::vector<char>>> candidates;

  if (scope.exists) {
    for (const auto& slot : scope.slots) {
      if (!slot.filled) {
        std::visit(
            ct::Overloaded{
                [&](const TypeRule*) {
                  candidates.emplace_back(slot.field->name, std::vector<char>{'='});
                },
                [&](const Struct*) {
                  candidates.emplace_back(slot.field->name, std::vector<char>{'=', '{'});
                },
            },
            _resolver.resolve(slot.field->type)
        );
      }
    }
  } else {
    for (const Function& function : _resolver.functions()) {
      candidates.emplace_back(function.name, std::vector<char>{'('});
    }
  }

  if (candidates.empty()) {
    return {};
  }

  return complete_names(input, scope.current_token_begin, context_len, candidates, {' '});
}

replxx::Replxx::hints_t
ReplxxCallbacks::hint(const std::string&, int& context_len, replxx::Replxx::Color& color) const {
  context_len = 0;
  color = replxx::Replxx::Color::GRAY;
  return {};
}

void ReplxxCallbacks::install(replxx::Replxx& replxx) const {
  replxx.set_highlighter_callback([this](const std::string& input, replxx::Replxx::colors_t& colors) {
    highlight(input, colors);
  });

  replxx.set_completion_callback([this](const std::string& input, int& context_len) {
    return complete(input, context_len);
  });

  replxx.set_hint_callback([this](const std::string& input, int& context_len, replxx::Replxx::Color& color) {
    return hint(input, context_len, color);
  });
}

} // namespace ct::request::interactive
