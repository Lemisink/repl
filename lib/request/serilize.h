#pragma once

#include "config/resolver.h"
#include "request/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ct::request {

class Serilize {
  const ct::TypeResolver& _resolver;

  std::vector<std::byte> serilize_int(const IntegerRule& rule, std::uint64_t value);
  std::vector<std::byte> serilize_string(const std::string& value);

  std::vector<std::byte> serilize_value(const Value& value);

public:
  explicit Serilize(const ct::TypeResolver& resolver);

  std::vector<std::byte> serilize(const Call& call);
};

} // namespace ct::request
