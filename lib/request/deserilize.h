#pragma once

#include "config/resolver.h"
#include "request/types.h"

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace ct::request {

class DeSerilize {
  const ct::TypeResolver& _resolver;

  Value deserilize_value(std::string_view type, const Filed* field, std::span<const std::byte>& data);

public:
  explicit DeSerilize(const ct::TypeResolver& resolver);

  Value deserilize(const Function& function, std::vector<std::byte>& data);
};

} // namespace ct::request
