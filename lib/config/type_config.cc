#include "type_config.h"

#include <glaze/glaze.hpp>

#include <fstream>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace ct::types;

namespace validate {

static constexpr auto valid_bits = [](const IntegerRule&, uint32_t bits) {
  return bits == 8 || bits == 16 || bits == 32 || bits == 64;
};

static constexpr auto valid_byte_order = [](const IntegerRule&, const std::string& byte_order) {
  return byte_order == "big_endian" || byte_order == "little_endian";
};

static constexpr auto valid_encoding = [](const StringRule&, const std::string& encoding) {
  return encoding == "ascii" || encoding == "utf8";
};

} // namespace validate

template <>
struct glz::meta<IntegerRule> {
  using T = IntegerRule;

  static constexpr auto value = glz::object(
      "signed",
      &T::signed_,
      "bits",
      glz::read_constraint<&T::bits, validate::valid_bits, "Invalid number of bits">,
      "byte_order",
      glz::read_constraint<&T::byte_order, validate::valid_byte_order, "Invalid byte order">
  );
};

template <>
struct glz::meta<StringRule> {
  using T = StringRule;

  static constexpr auto value =
      glz::object("encoding", glz::read_constraint<&T::encoding, validate::valid_encoding, "Invalid encoding">);
};

template <>
struct glz::meta<TypeRule> {
  static constexpr std::string_view tag = "category";
  static constexpr auto ids = std::array{"integer", "string"};
};

template <>
struct glz::meta<TypesConfigFile> {
  using T = TypesConfigFile;

  static constexpr auto value = glz::object("version", &T::version, "types", &T::types);
};

std::string TypeConfig::read(const std::string& path) {
  std::ifstream file(path);

  if (!file.is_open()) {
    throw std::runtime_error("Cannot open config file: " + path);
  }

  std::ostringstream buffer;

  buffer << file.rdbuf();

  if (buffer.bad()) {
    throw std::runtime_error("Cannot read config file: " + path);
  }

  return buffer.str();
}

void TypeConfig::load(std::string_view path) {
  std::string config = read(std::string(path));

  TypesConfigFile parsed_config;
  const auto error = glz::read<glz::opts{.error_on_missing_keys = true}>(parsed_config, config);
  if (error) {
    throw std::runtime_error(glz::format_error(error, config));
  }

  _types = std::move(parsed_config.types);
}

std::set<std::string> TypeConfig::names() const {
  return _types | std::views::keys | std::ranges::to<std::set>();
}

bool TypeConfig::contains(const std::string& name) const {
  return _types.contains(name);
}
