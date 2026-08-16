#include "common/overloaded.h"
#include "config/resolver.h"
#include "config/schema/schema.h"
#include "config/type_config.h"
#include "request/checker.h"
#include "request/deserilize.h"
#include "request/interactive/replexx_callback.h"
#include "request/parser/parser.h"
#include "request/serilize.h"
#include "rpc/client.h"

#include <boost/program_options.hpp>

#include <cstdint>
#include <fstream>
#include <iostream>
#include <replxx.hxx>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace {

namespace po = boost::program_options;

struct Options {
  std::string host = "127.0.0.1";
  std::uint16_t port = 8080;
  std::string path;
  std::string schema_path;
  std::string types_config_path = "config/types.json";
  bool no_tty = false;
};

std::string read_all(std::istream& input) {
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

std::string read_file(const std::string& path) {
  std::ifstream file(path);
  if (!file) {
    throw std::runtime_error("Cannot open file: " + path);
  }

  return read_all(file);
}

Options parse_options(int argc, char** argv) {
  Options options;
  po::options_description description("Options");

  description.add_options()
      ("schema", po::value(&options.schema_path)->required(), "schema file")
      ("types-config", po::value(&options.types_config_path), "types configuration file")
      ("rpc-host", po::value(&options.host), "RPC host")
      ("rpc-port",
       po::value<std::int64_t>()->notifier([&options](std::int64_t port) {
         if (!std::in_range<std::uint16_t>(port)) {
           throw std::runtime_error("Invalid RPC port: " + std::to_string(port));
         }
         options.port = static_cast<std::uint16_t>(port);
       }),
       "RPC port")
      ("rpc-path", po::value(&options.path), "RPC path")
      ("no-tty", po::bool_switch(&options.no_tty), "disable interactive terminal");

  po::variables_map values;
  po::store(po::parse_command_line(argc, argv, description), values);
  po::notify(values);

  return options;
}

void print_value(
    std::ostream& out,
    const ct::request::Value& value,
    std::string_view type,
    const ct::TypeResolver& resolver
) {
  std::visit(
      ct::Overloaded{
          [&](const ct::request::IntegerValue& integer) {
            const auto& rule = std::get<IntegerRule>(resolver.primitive_type(type));
            if (rule.signed_ && rule.bits == 32) {
              out << static_cast<std::int32_t>(integer.value);
            } else if (rule.signed_) {
              out << static_cast<std::int64_t>(integer.value);
            } else {
              out << integer.value;
            }
          },
          [&](const ct::request::StringValue& string) {
            out << '"' << string.value << '"';
          },
          [&](const ct::request::StructValue& object) {
            const Struct& struct_ = resolver.struct_type(type);
            out << struct_.name << '{';
            for (std::size_t i = 0; i < object.fields.size(); ++i) {
              if (i != 0) {
                out << ", ";
              }
              out << struct_.fields[i].name << '=';
              print_value(out, object.fields[i], struct_.fields[i].type, resolver);
            }
            out << '}';
          },
          [&](const ct::request::RawValue&) {
            std::unreachable();
          },
      },
      value.data
  );
}

void handle_line(
    const std::string& line,
    ct::request::RequestParser& parser,
    ct::request::Checker& checker,
    ct::request::Serilize& serializer,
    ct::request::DeSerilize& deserializer,
    ct::rpc::Client& client,
    const ct::TypeResolver& resolver
) {
  try {
    auto call = parser.parse_call(line);
    checker.validate(call);
    auto request = serializer.serilize(call);
    auto response = client.send(request);
    print_value(std::cout, deserializer.deserilize(*call.function, response), call.function->return_type, resolver);
    std::cout << std::endl;
  } catch (const std::exception& error) {
    std::cout << "Error: " << error.what() << std::endl;
  }
}

void run_no_tty(
    ct::request::RequestParser& parser,
    ct::request::Checker& checker,
    ct::request::Serilize& serializer,
    ct::request::DeSerilize& deserializer,
    ct::rpc::Client& client,
    const ct::TypeResolver& resolver
) {
  std::string line;
  while (std::getline(std::cin, line)) {
    if (!line.empty()) {
      handle_line(line, parser, checker, serializer, deserializer, client, resolver);
    }
  }
}

void run_tty(
    ct::request::RequestParser& parser,
    ct::request::Checker& checker,
    ct::request::Serilize& serializer,
    ct::request::DeSerilize& deserializer,
    ct::rpc::Client& client,
    const ct::TypeResolver& resolver
) {
  replxx::Replxx replxx;
  ct::request::interactive::ReplxxCallbacks callbacks(parser, resolver);
  callbacks.install(replxx);
  replxx.set_complete_on_empty(true);

  while (const char* input = replxx.input(">> ")) {
    const std::string line = input;

    if (line.empty()) {
      continue;
    }

    if (line == "exit") {
      break;
    }

    replxx.history_add(line);
    handle_line(line, parser, checker, serializer, deserializer, client, resolver);
  }

  std::cout << "Goodbye!" << std::endl;
}

} // namespace

int main(int argc, char** argv) {
  try {
    const Options options = parse_options(argc, argv);

    ct::types::TypeConfig config;
    config.load(options.types_config_path);

    const std::string schema_input = read_file(options.schema_path);
    ct::schema::SchemaParser schema(schema_input, config.names());

    ct::TypeResolver resolver(config, schema);
    ct::request::RequestParser parser(resolver);
    ct::request::Checker checker(resolver);
    ct::request::Serilize serializer(resolver);
    ct::request::DeSerilize deserializer(resolver);
    ct::rpc::Client client(options.host, options.port, options.path);

    if (options.no_tty) {
      run_no_tty(parser, checker, serializer, deserializer, client, resolver);
    } else {
      run_tty(parser, checker, serializer, deserializer, client, resolver);
    }

    return 0;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << std::endl;
    return 1;
  }
}
