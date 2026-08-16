#pragma once

#include "common/parser.h"
#include "config/schema/builder.h"
#include "config/schema/types.h"

#include <boost/fusion/adapted/std_pair.hpp>
#include <boost/fusion/include/adapt_struct.hpp>
#include <boost/spirit/home/x3.hpp>

#include <map>
#include <string>

namespace x3 = boost::spirit::x3;

BOOST_FUSION_ADAPT_STRUCT(Struct, name, fields);
BOOST_FUSION_ADAPT_STRUCT(Function, name, return_type, arguments);
BOOST_FUSION_ADAPT_STRUCT(Filed, type, name);

namespace ct::schema {

struct builder_tag {};

struct pair_tag : ct::parser::AnnotatePosition {};

struct struct_tag : ct::parser::AnnotatePosition {};

struct function_tag : ct::parser::AnnotatePosition {};

const x3::rule<class word_tag, std::string> word = "word";
const x3::rule<pair_tag, Filed> pair = "pair";
const x3::rule<struct_tag, Struct> struct_ = "struct";
const x3::rule<function_tag, Function> function = "function";

struct schema_tag : ct::parser::ParserErrorHandler {};

const x3::rule<schema_tag, Schema> schema = "schema";

const auto ident_char = ct::parser::ident_char;
const auto word_def = ct::parser::word_def;

const auto pair_def = word > word > ';';

const auto struct__def = x3::lexeme[x3::lit("struct") >> !ident_char] > word > '{' > *pair > '}';

const auto function_def = x3::lexeme[x3::lit("fn") >> !ident_char] > word > x3::lit("->") > word > '{' > *pair > '}';

const auto trash = x3::lexeme[+~x3::space];

auto push_struct = [](auto& ctx) {
  auto& builder = x3::get<builder_tag>(ctx).get();
  auto& schema = x3::_val(ctx);
  builder.add_type(x3::_attr(ctx), schema);
};

auto push_function = [](auto& ctx) {
  auto& builder = x3::get<builder_tag>(ctx).get();
  auto& schema = x3::_val(ctx);
  builder.add_function(x3::_attr(ctx), schema);
};

auto trash_error = [](auto& ctx) {
  auto& handler = x3::get<x3::error_handler_tag>(ctx).get();
  auto where = x3::_where(ctx);

  handler(where.begin(), "Error: expected declaration: struct or fn");

  throw std::runtime_error("Invalid schema");
};

const auto schema_def = *(struct_[push_struct] | function[push_function] | trash[trash_error]) > x3::eoi;

BOOST_SPIRIT_DEFINE(word, pair, struct_, function, schema);

} // namespace ct::schema
