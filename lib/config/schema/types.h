#pragma once

#include <boost/spirit/home/x3/support/ast/position_tagged.hpp>

#include <map>
#include <string>
#include <vector>

struct Filed : boost::spirit::x3::position_tagged {
  std::string type;
  std::string name;
};

struct Function : boost::spirit::x3::position_tagged {
  std::string name;
  std::string return_type;
  std::vector<Filed> arguments;
};

struct Struct : boost::spirit::x3::position_tagged {
  std::string name;
  std::vector<Filed> fields;
};

struct Schema {
  std::vector<Function> functions;
  std::vector<Struct> structs;
};
