#include "serilize.h"

#include "common/overloaded.h"

#include <boost/hash2/xxhash.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <variant>

using namespace ct::request;

namespace {

void push_u32_be(std::vector<std::byte>& out, std::uint32_t x) {
  out.push_back(std::byte((x >> 24) & 0xFF));
  out.push_back(std::byte((x >> 16) & 0xFF));
  out.push_back(std::byte((x >> 8) & 0xFF));
  out.push_back(std::byte(x & 0xFF));
}

} // namespace

Serilize::Serilize(const ct::TypeResolver& resolver)
    : _resolver(resolver) {}

std::vector<std::byte> Serilize::serilize_int(const IntegerRule& rule, std::uint64_t value) {
  std::vector<std::byte> result;
  const std::size_t bytes = rule.bits / 8;

  if (rule.byte_order == "big_endian") {
    for (std::size_t i = bytes; i > 0; i--) {
      result.push_back(std::byte((value >> ((i - 1) * 8)) & 0xFF));
    }
    return result;
  }

  for (std::size_t i = 0; i < bytes; i++) {
    result.push_back(std::byte((value >> (i * 8)) & 0xFF));
  }

  return result;
}

std::vector<std::byte> Serilize::serilize_string(const std::string& value) {
  if (value.size() > std::numeric_limits<std::uint32_t>::max()) {
    throw std::runtime_error("String is too long");
  }

  std::vector<std::byte> result;
  push_u32_be(result, static_cast<std::uint32_t>(value.size()));

  for (unsigned char ch : value) {
    result.push_back(std::byte(ch));
  }

  return result;
}

std::vector<std::byte> Serilize::serilize_value(const Value& value) {
  std::vector<std::byte> result;
  const std::string& type = value.schema_field->type;

  std::visit(
      ct::Overloaded{
          [&](const IntegerValue& integer) {
            std::vector<std::byte> buffer =
                serilize_int(std::get<IntegerRule>(_resolver.primitive_type(type)), integer.value);
            result.insert(result.end(), buffer.begin(), buffer.end());
          },
          [&](const StringValue& string) {
            std::vector<std::byte> buffer = serilize_string(string.value);
            result.insert(result.end(), buffer.begin(), buffer.end());
          },
          [&](const StructValue& object) {
            for (const Value& field : object.fields) {
              std::vector<std::byte> buffer = serilize_value(field);
              result.insert(result.end(), buffer.begin(), buffer.end());
            }
          },
          [&](const RawValue&) {
            std::unreachable();
          }
      },
      value.data
  );

  return result;
}

std::vector<std::byte> Serilize::serilize(const Call& call) {
  std::vector<std::byte> result;
  const Function& function = *call.function;

  {
    boost::hash2::xxhash_32 hash;
    hash.update(function.name.data(), function.name.size());
    push_u32_be(result, hash.result());
  }

  for (const Value& value : call.arguments) {
    std::vector<std::byte> buffer = serilize_value(value);
    result.insert(result.end(), buffer.begin(), buffer.end());
  }

  return result;
}
