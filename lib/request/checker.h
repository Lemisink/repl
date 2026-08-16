#pragma once

#include "config/resolver.h"
#include "request/types.h"

#include <cstdint>
#include <string>

namespace ct::request {

class Checker {
  const ct::TypeResolver& _resolver;

  std::uint64_t check_int(const IntegerRule& rule, const std::string& value);
  std::string check_string(const StringRule& rule, const std::string& value);

public:
  explicit Checker(const ct::TypeResolver& resolver);

  void validate(Call& call);
  void validate(Value& value);
};

} // namespace ct::request
