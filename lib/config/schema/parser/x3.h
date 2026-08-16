#pragma once

#include "config/schema/types.h"

#include <set>
#include <string>
#include <string_view>

namespace ct::schema::parser {

Schema parse_schema_x3(std::string_view input, std::set<std::string> known_types);

} // namespace ct::schema::parser
