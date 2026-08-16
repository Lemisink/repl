#include "deserilize.h"

#include "common/overloaded.h"

#include <cstring>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>

using namespace ct::request;

namespace {

std::uint64_t read_integer(std::span<const std::byte>& data, const IntegerRule& rule) {
  const std::size_t bytes = rule.bits / 8;

  if (data.size() < bytes) {
    throw std::runtime_error("Invalid response");
  }

  std::uint64_t value = 0;

  if (rule.byte_order == "big_endian") {
    for (std::size_t i = 0; i < bytes; i++) {
      value = (value << 8) | std::to_integer<std::uint8_t>(data[i]);
    }
  } else {
    for (std::size_t i = 0; i < bytes; i++) {
      value |= std::uint64_t{std::to_integer<std::uint8_t>(data[i])} << (8 * i);
    }
  }

  data = data.subspan(bytes);
  return value;
}

std::string read_string(std::span<const std::byte>& data) {
  std::uint32_t length = 0;
  if (data.size() < sizeof(length)) {
    throw std::runtime_error("Invalid response");
  }

  std::memcpy(&length, data.data(), sizeof(length));
  data = data.subspan(sizeof(length));

  if (data.size() < length) {
    throw std::runtime_error("Invalid response");
  }

  std::string value(reinterpret_cast<const char*>(data.data()), length);
  data = data.subspan(length);
  return value;
}

} // namespace

DeSerilize::DeSerilize(const ct::TypeResolver& resolver)
    : _resolver(resolver) {}

Value DeSerilize::deserilize_value(std::string_view type, const Filed* field, std::span<const std::byte>& data) {
  if (_resolver.is_primitive(type)) {
    const TypeRule& rule = _resolver.primitive_type(type);
    return std::visit(
        ct::Overloaded{
            [&](const IntegerRule& integer_rule) {
              return Value{field, IntegerValue{read_integer(data, integer_rule)}};
            },
            [&](const StringRule&) {
              return Value{field, StringValue{read_string(data)}};
            },
        },
        rule
    );
  }

  StructValue object;
  for (const Filed& child : _resolver.struct_type(type).fields) {
    object.fields.push_back(deserilize_value(child.type, &child, data));
  }
  return Value{field, std::move(object)};
}

Value DeSerilize::deserilize(const Function& function, std::vector<std::byte>& data) {
  std::span<const std::byte> input(data.data(), data.size());
  return deserilize_value(function.return_type, nullptr, input);
}
