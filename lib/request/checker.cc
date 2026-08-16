#include "checker.h"

#include "common/overloaded.h"

#include <boost/locale/encoding_utf.hpp>

#include <charconv>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <variant>

using namespace ct::request;

namespace conv = boost::locale::conv;

Checker::Checker(const ct::TypeResolver& resolver)
    : _resolver(resolver) {}

void Checker::validate(Call& call) {
  for (auto& argument : call.arguments) {
    validate(argument);
  }
}

std::string Checker::check_string(const StringRule& rule, const std::string& value) {
  if (rule.encoding == "ascii") {
    for (unsigned char ch : value) {
      if (ch > 0x7F) {
        throw std::runtime_error("String is not ASCII");
      }
    }
    return value;
  } else if (rule.encoding == "utf8") {
    try {
      (void) conv::utf_to_utf<char32_t>(value, conv::stop);
    } catch (const conv::conversion_error&) {
      throw std::runtime_error("String is not valid UTF-8");
    }
    return value;
  } else {
    throw std::runtime_error("Unknown string encoding: " + rule.encoding);
  }
}

std::uint64_t Checker::check_int(const IntegerRule& rule, const std::string& value) {
  if (value.empty()) {
    throw std::runtime_error("Expected integer");
  }

  auto parse = [](const std::string& value, auto parsed, auto min, auto max) {
    const auto* first = value.data();
    const auto* last = value.data() + value.size();
    const auto [ptr, ec] = std::from_chars(first, last, parsed, 10);

    if (ec == std::errc::result_out_of_range) {
      throw std::runtime_error("Integer out of range: " + value);
    } else if (ec != std::errc{} || ptr != last) {
      throw std::runtime_error("Invalid integer: " + value);
    } else if (parsed < min || parsed > max) {
      throw std::runtime_error("Integer out of range: " + value);
    }

    return parsed;
  };

  if (rule.signed_) {
    std::int64_t min = std::numeric_limits<std::int64_t>::min();
    std::int64_t max = std::numeric_limits<std::int64_t>::max();

    if (rule.bits < 64) {
      max = (std::int64_t{1} << (rule.bits - 1)) - 1;
      min = -1 - max;
    }

    return static_cast<std::uint64_t>(parse(value, std::int64_t{}, min, max));
  } else if (value.front() == '-') {
    throw std::runtime_error("Unexpected negative sign: " + value);
  } else {
    const std::uint64_t max =
        rule.bits == 64 ? std::numeric_limits<std::uint64_t>::max() : (std::uint64_t{1} << rule.bits) - 1;
    return parse(value, std::uint64_t{}, std::uint64_t{}, max);
  }
}

void Checker::validate(Value& value) {
  if (value.schema_field == nullptr) {
    throw std::runtime_error("Value is not bound to schema");
  }

  const std::string& type = value.schema_field->type;

  std::visit(
      ct::Overloaded{
          [&](const TypeRule* rule) {
            const auto* raw = std::get_if<RawValue>(&value.data);
            if (raw == nullptr) {
              throw std::runtime_error("Expected raw value");
            }

            std::visit(
                ct::Overloaded{
                    [&](const IntegerRule& integer_rule) {
                      value.data = IntegerValue{check_int(integer_rule, raw->value)};
                    },
                    [&](const StringRule& string_rule) {
                      if (!raw->quoted) {
                        throw std::runtime_error("Expected quoted string");
                      }
                      value.data = StringValue{check_string(string_rule, raw->value)};
                    },
                },
                *rule
            );
          },
          [&](const Struct* struct_) {
            auto* object = std::get_if<StructValue>(&value.data);
            if (object == nullptr) {
              throw std::runtime_error("Expected struct value");
            }

            if (object->fields.size() != struct_->fields.size()) {
              throw std::runtime_error("Invalid number of fields");
            }

            for (auto& field : object->fields) {
              validate(field);
            }
          },
      },
      _resolver.resolve_type(type)
  );
}
