#include "x3.h"

#include "common/overloaded.h"
#include "common/parser.h"

#include <boost/spirit/home/x3.hpp>

#include <cctype>
#include <cstddef>
#include <functional>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace x3 = boost::spirit::x3;

using namespace ct::request;

namespace {

struct builder_tag {};

struct RequestBuilder {
  const ct::TypeResolver& resolver;
  std::string_view input;
  Call call;

  RequestBuilder(const ct::TypeResolver& resolver, std::string_view input)
      : resolver(resolver)
      , input(input) {}

  struct Scope {
    using Owner = std::variant<const Function*, const Struct*>;

    struct Slot {
      std::reference_wrapper<Value> value;
      bool filled = false;
    };

    Owner owner;
    std::vector<Slot> slots;
  };

  std::vector<Scope> scopes;
  std::vector<std::reference_wrapper<Value>> active_values;
  std::vector<ct::request::parser::Token> tokens;
  std::size_t parsed_end = 0;
  std::size_t current_token_begin = 0;
  bool failed = false;
  std::string error;

  void fail(std::string message) {
    if (!failed) {
      failed = true;
      error = std::move(message);
    }
  }
};

template <bool Strict, class Left, class Right>
constexpr auto seq(const Left& left, const Right& right) {
  if constexpr (Strict) {
    return left > right;
  } else {
    return left >> right;
  }
}

template <bool Strict, class First, class Second, class... Rest>
constexpr auto seq(const First& first, const Second& second, const Rest&... rest) {
  return seq<Strict>(seq<Strict>(first, second), rest...);
}

RequestBuilder& get_builder(auto& ctx) {
  return x3::get<builder_tag>(ctx).get();
}

std::size_t offset(std::string_view input, const ct::parser::Iterator& iterator) {
  return static_cast<std::size_t>(std::distance(input.begin(), iterator.base()));
}

ct::request::parser::SourceRange source_range(RequestBuilder& builder, const auto& where) {
  return {
      .begin = offset(builder.input, where.begin()),
      .end = offset(builder.input, where.end()),
  };
}

std::string text(const auto& where) {
  return {where.begin().base(), where.end().base()};
}

void add_token(
    RequestBuilder& builder,
    ct::request::parser::TokenKind kind,
    ct::request::parser::SourceRange range,
    bool current_token = false
) {
  builder.tokens.push_back({.kind = kind, .range = range});
  if (range.end > builder.parsed_end) {
    builder.parsed_end = range.end;
  }
  builder.current_token_begin = current_token ? range.begin : range.end;
}

void consume_trailing_spaces(RequestBuilder& builder) {
  while (builder.parsed_end < builder.input.size() &&
         std::isspace(static_cast<unsigned char>(builder.input[builder.parsed_end]))) {
    ++builder.parsed_end;
  }
}

ct::request::parser::CompletionScope
completion_scope(const RequestBuilder& builder, const RequestBuilder::Scope& scope) {
  ct::request::parser::CompletionScope result;
  result.exists = true;
  result.parsed_end = builder.parsed_end;
  result.current_token_begin = builder.current_token_begin;
  result.owner = scope.owner;
  result.slots.reserve(scope.slots.size());

  for (const auto& slot : scope.slots) {
    result.slots.push_back({
        .field = slot.value.get().schema_field,
        .filled = slot.filled,
    });
  }

  return result;
}

void reject(auto& ctx, RequestBuilder& builder, std::string message) {
  builder.fail(std::move(message));
  x3::_pass(ctx) = false;
}

void check_complete(auto& ctx, RequestBuilder& builder, const RequestBuilder::Scope& scope) {
  for (const auto& slot : scope.slots) {
    if (!slot.filled) {
      std::visit(
          ct::Overloaded{
              [&](const Function*) {
                reject(ctx, builder, "Missing argument: " + slot.value.get().schema_field->name);
              },
              [&](const Struct*) {
                reject(ctx, builder, "Missing field: " + slot.value.get().schema_field->name);
              },
          },
          scope.owner
      );

      return;
    }
  }
}

void push_scope(RequestBuilder& builder, const Function& function) {
  builder.call.function = &function;
  builder.call.arguments.resize(function.arguments.size());

  for (std::size_t i = 0; i < function.arguments.size(); ++i) {
    builder.call.arguments[i].schema_field = &function.arguments[i];
  }

  RequestBuilder::Scope scope;
  scope.owner = &function;
  scope.slots.reserve(builder.call.arguments.size());
  for (auto& argument : builder.call.arguments) {
    scope.slots.push_back({.value = std::ref(argument)});
  }
  builder.scopes.push_back(std::move(scope));
}

void push_scope(RequestBuilder& builder, const Struct& struct_, StructValue& object) {
  object.fields.resize(struct_.fields.size());

  for (std::size_t i = 0; i < struct_.fields.size(); ++i) {
    object.fields[i].schema_field = &struct_.fields[i];
  }

  RequestBuilder::Scope scope;
  scope.owner = &struct_;
  scope.slots.reserve(object.fields.size());
  for (auto& field : object.fields) {
    scope.slots.push_back({.value = std::ref(field)});
  }
  builder.scopes.push_back(std::move(scope));
}

void bind_named_value(auto& ctx, RequestBuilder& builder, std::string_view name) {
  if (builder.scopes.empty()) {
    reject(ctx, builder, "Internal parser error: no active scope");
    return;
  }

  auto& scope = builder.scopes.back();

  for (auto& slot : scope.slots) {
    Value& value = slot.value.get();
    if (value.schema_field->name != name) {
      continue;
    }

    if (slot.filled) {
      reject(ctx, builder, "Duplicate value: " + std::string(name));
      return;
    }

    builder.active_values.push_back(std::ref(value));
    return;
  }

  std::visit(
      ct::Overloaded{
          [&](const Function* function) {
            reject(ctx, builder, "Unknown argument: " + std::string(name) + " in function " + function->name);
          },
          [&](const Struct* struct_) {
            reject(ctx, builder, "Unknown field: " + std::string(name) + " in struct " + struct_->name);
          },
      },
      scope.owner
  );
}

void mark_active_value_filled(auto& ctx, RequestBuilder& builder) {
  if (builder.scopes.empty() || builder.active_values.empty()) {
    reject(ctx, builder, "Internal parser error: no active named value");
    return;
  }

  Value& active = builder.active_values.back().get();
  auto& scope = builder.scopes.back();

  for (auto& slot : scope.slots) {
    if (&slot.value.get() == &active) {
      slot.filled = true;
      return;
    }
  }

  reject(ctx, builder, "Internal parser error: active value is not in current scope");
}

void begin_object(auto& ctx, RequestBuilder& builder, std::string_view explicit_type) {
  if (builder.active_values.empty()) {
    reject(ctx, builder, "Internal parser error: no active value");
    return;
  }

  Value& value = builder.active_values.back().get();

  std::visit(
      ct::Overloaded{
          [&](const TypeRule*) {
            reject(ctx, builder, "Expected primitive value: " + value.schema_field->name);
          },
          [&](const Struct* struct_) {
            if (!explicit_type.empty() && explicit_type != struct_->name) {
              reject(ctx, builder, "Expected struct " + struct_->name + ", got " + std::string(explicit_type));
              return;
            }

            value.data = StructValue{};
            auto& object = std::get<StructValue>(value.data);
            push_scope(builder, *struct_, object);
          },
      },
      builder.resolver.resolve_type(value.schema_field->type)
  );
}

void end_object(auto& ctx, RequestBuilder& builder) {
  if (builder.scopes.empty() || builder.active_values.empty()) {
    reject(ctx, builder, "Internal parser error: no active object");
    return;
  }

  check_complete(ctx, builder, builder.scopes.back());
  if (!x3::_pass(ctx)) {
    return;
  }
  builder.scopes.pop_back();
  builder.active_values.pop_back();
}

void set_raw(auto& ctx, RequestBuilder& builder, std::string value, bool quoted) {
  if (builder.active_values.empty()) {
    reject(ctx, builder, "Internal parser error: no active value");
    return;
  }

  Value& target = builder.active_values.back().get();

  std::visit(
      ct::Overloaded{
          [&](const TypeRule*) {
            target.data = RawValue{std::move(value), quoted};
            builder.active_values.pop_back();
          },
          [&](const Struct*) {
            reject(ctx, builder, "Expected struct value: " + target.schema_field->name);
          },
      },
      builder.resolver.resolve_type(target.schema_field->type)
  );
}

const x3::rule<class word_tag, std::string> word = "word";
const x3::rule<class strict_raw_tag> strict_raw = "value";
const x3::rule<class prefix_raw_tag> prefix_raw = "value";
const x3::rule<class strict_named_tag> strict_named = "named value";
const x3::rule<class prefix_named_tag> prefix_named = "named value";
const x3::rule<class strict_value_tag> strict_value = "value";
const x3::rule<class prefix_value_tag> prefix_value = "value";
const x3::rule<class strict_object_tag> strict_object = "object";
const x3::rule<class prefix_object_tag> prefix_object = "object";

struct strict_call_tag : ct::parser::ParserErrorHandler {};

struct prefix_call_tag : ct::parser::ParserErrorHandler {};

const x3::rule<strict_call_tag> strict_call = "request";
const x3::rule<prefix_call_tag> prefix_call = "request";
const x3::rule<class open_paren_tag> open_paren = "'('";
const x3::rule<class close_paren_tag> close_paren = "')'";
const x3::rule<class open_brace_tag> open_brace = "'{'";
const x3::rule<class close_brace_tag> close_brace = "'}'";
const x3::rule<class assign_tag> assign = "'='";
const x3::rule<class double_quote_tag> double_quote = "'\"'";
const x3::rule<class single_quote_tag> single_quote = "'''";
const x3::rule<class comma_tag> comma = "','";

const auto word_def = ct::parser::word_def;
const auto raw_word = x3::raw[word];

const auto strict_quoted_double = x3::lexeme[seq<true>(double_quote >> *(x3::char_ - '"'), double_quote)];
const auto prefix_quoted_double = x3::lexeme[seq<false>(double_quote >> *(x3::char_ - '"'), double_quote)];

const auto strict_quoted_single = x3::lexeme[seq<true>(single_quote >> *(x3::char_ - '\''), single_quote)];
const auto prefix_quoted_single = x3::lexeme[seq<false>(single_quote >> *(x3::char_ - '\''), single_quote)];

const auto raw_delimiter = x3::space | x3::char_(",)}{\"'");
const auto bare = x3::lexeme[+(x3::char_ - raw_delimiter)];

auto begin_call = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  const auto range = x3::_attr(ctx);
  const std::string name = text(range);
  add_token(builder, ct::request::parser::TokenKind::Function, source_range(builder, range), true);

  const Function* function = builder.resolver.find_function(name);
  if (function == nullptr) {
    reject(ctx, builder, "Unknown function: " + name);
    return;
  }

  push_scope(builder, *function);
};

auto end_call = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  if (builder.scopes.empty()) {
    reject(ctx, builder, "Internal parser error: no active call");
    return;
  }

  check_complete(ctx, builder, builder.scopes.back());
  if (!x3::_pass(ctx)) {
    return;
  }

  builder.scopes.pop_back();
};

auto begin_named_value = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  const auto range = x3::_attr(ctx);
  const std::string name = text(range);
  add_token(builder, ct::request::parser::TokenKind::Field, source_range(builder, range), true);

  bind_named_value(ctx, builder, name);
};

auto finish_assign = [](auto& ctx) {
  mark_active_value_filled(ctx, get_builder(ctx));
};

auto begin_typed_object = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  const auto raw_range = x3::_attr(ctx);
  const std::string matched = text(raw_range);
  const auto type_size = matched.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
  const std::string type = matched.substr(0, type_size);
  auto range = source_range(builder, raw_range);
  range.end = range.begin + type.size();

  add_token(builder, ct::request::parser::TokenKind::Type, range, true);
  begin_object(ctx, builder, type);
};

auto begin_anonymous_object = [](auto& ctx) {
  begin_object(ctx, get_builder(ctx), {});
};

auto finish_object = [](auto& ctx) {
  end_object(ctx, get_builder(ctx));
};

auto finish_raw = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  const auto raw_range = x3::_attr(ctx);
  const auto range = source_range(builder, raw_range);
  const std::string matched = text(raw_range);
  const auto kind = !matched.empty() && (matched.front() == '"' || matched.front() == '\'')
                      ? ct::request::parser::TokenKind::String
                      : ct::request::parser::TokenKind::Raw;

  add_token(builder, kind, range, true);

  if (kind == ct::request::parser::TokenKind::String && matched.size() >= 2 && matched.back() == matched.front()) {
    set_raw(ctx, builder, matched.substr(1, matched.size() - 2), true);
  } else {
    set_raw(ctx, builder, matched, false);
  }
};

auto punctuation = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  add_token(builder, ct::request::parser::TokenKind::Punctuation, source_range(builder, x3::_attr(ctx)));
};

auto assign_punctuation = [](auto& ctx) {
  auto& builder = get_builder(ctx);
  const std::size_t current_token_begin = builder.current_token_begin;
  add_token(builder, ct::request::parser::TokenKind::Punctuation, source_range(builder, x3::_attr(ctx)));
  builder.current_token_begin = current_token_begin;
};

const auto open_paren_def = x3::raw[x3::lit('(')][punctuation];
const auto close_paren_def = x3::raw[x3::lit(')')][punctuation];
const auto open_brace_def = x3::raw[x3::lit('{')][punctuation];
const auto close_brace_def = x3::raw[x3::lit('}')][punctuation];
const auto assign_def = x3::raw[x3::lit('=')][assign_punctuation];
const auto double_quote_def = x3::raw[x3::lit('"')][punctuation];
const auto single_quote_def = x3::raw[x3::lit('\'')][punctuation];
const auto comma_def = x3::raw[x3::lit(',')][punctuation];

const auto strict_raw_def = x3::raw[strict_quoted_double | strict_quoted_single | bare][finish_raw];
const auto prefix_raw_def = x3::raw[prefix_quoted_double | prefix_quoted_single | bare][finish_raw];

const auto object_start = x3::raw[word >> open_brace][begin_typed_object] | open_brace[begin_anonymous_object];

const auto strict_named_def = seq<true>(raw_word[begin_named_value], assign[finish_assign], strict_value);
const auto prefix_named_def = seq<false>(raw_word[begin_named_value], assign[finish_assign], prefix_value);

const auto strict_object_def = seq<true>(object_start, -(strict_named % comma), close_brace, x3::eps[finish_object]);
const auto prefix_object_def = seq<false>(object_start, -(prefix_named % comma), close_brace, x3::eps[finish_object]);

const auto strict_value_def = strict_object | strict_raw;
const auto prefix_value_def = prefix_object | prefix_raw;

const auto strict_call_def =
    seq<true>(raw_word[begin_call], open_paren, -(strict_named % comma), close_paren, x3::eps[end_call], x3::eoi);
const auto prefix_call_def =
    seq<false>(raw_word[begin_call], open_paren, -(prefix_named % comma), close_paren, x3::eps[end_call], x3::eoi);

BOOST_SPIRIT_DEFINE(
    word,
    strict_raw,
    prefix_raw,
    strict_named,
    prefix_named,
    strict_value,
    prefix_value,
    strict_object,
    prefix_object,
    strict_call,
    prefix_call,
    open_paren,
    close_paren,
    open_brace,
    close_brace,
    assign,
    double_quote,
    single_quote,
    comma
);

RequestBuilder parse_prefix_builder(std::string_view input, const ct::TypeResolver& resolver) {
  RequestBuilder builder{resolver, input};
  ct::parser::Iterator first(input.begin());
  ct::parser::Iterator last(input.end());

  std::ostringstream ignored_errors;
  x3::error_handler<ct::parser::Iterator> error_handler(first, last, ignored_errors);
  const auto parser_with_context =
      x3::with<builder_tag>(std::ref(builder))[x3::with<x3::error_handler_tag>(std::ref(error_handler))[prefix_call]];

  static_cast<void>(x3::phrase_parse(first, last, parser_with_context, x3::space));
  builder.parsed_end = std::max(builder.parsed_end, offset(input, first));
  consume_trailing_spaces(builder);
  return builder;
}

} // namespace

Call ct::request::parser::parse_call_x3(std::string_view input, const ct::TypeResolver& resolver) {
  RequestBuilder builder{resolver, input};
  std::ostringstream errors;

  ct::parser::Iterator first(input.begin());
  ct::parser::Iterator last(input.end());

  x3::error_handler<ct::parser::Iterator> error_handler(first, last, errors);

  const auto parser_with_context =
      x3::with<builder_tag>(std::ref(builder))[x3::with<x3::error_handler_tag>(std::ref(error_handler))[strict_call]];

  const bool ok = x3::phrase_parse(first, last, parser_with_context, x3::space);

  if (!ok) {
    if (builder.failed) {
      throw std::runtime_error(builder.error);
    }

    throw std::runtime_error("Failed to parse request\n" + errors.str());
  }

  return std::move(builder.call);
}

std::vector<ct::request::parser::Token>
ct::request::parser::parse_tokens_x3(std::string_view input, const ct::TypeResolver& resolver) {
  auto builder = parse_prefix_builder(input, resolver);
  return std::move(builder.tokens);
}

ct::request::parser::CompletionScope
ct::request::parser::parse_completion_scope_x3(std::string_view input, const ct::TypeResolver& resolver) {
  auto builder = parse_prefix_builder(input, resolver);

  if (builder.scopes.empty()) {
    ct::request::parser::CompletionScope result;
    result.parsed_end = builder.parsed_end;
    result.current_token_begin = builder.current_token_begin;
    return result;
  }

  return completion_scope(builder, builder.scopes.back());
}
