add_library(repl-lib)

# Add sources
target_sources(repl-lib
    PUBLIC FILE_SET HEADERS FILES
        "common/overloaded.h"
        "common/parser.h"
        "config/resolver.h"
        "config/schema/builder.h"
        "config/schema/parser/grammar.h"
        "config/schema/parser/x3.h"
        "config/schema/schema.h"
        "config/schema/types.h"
        "request/checker.h"
        "request/deserilize.h"
        "request/interactive/replexx_callback.h"
        "request/parser/parser.h"
        "request/parser/x3.h"
        "request/serilize.h"
        "request/types.h"
        "config/type_config.h"
        "config/types.h"
    PRIVATE
        "config/resolver.cc"
        "config/schema/builder.cc"
        "config/schema/parser/x3.cc"
        "config/schema/schema.cc"
        "config/type_config.cc"
        "request/checker.cc"
        "request/deserilize.cc"
        "request/interactive/replexx_callback.cc"
        "request/parser/parser.cc"
        "request/parser/x3.cc"
        "request/serilize.cc"
)

target_link_libraries(repl-lib PUBLIC bytepack glaze::glaze replxx::replxx Boost::headers)

add_subdirectory(rpc)
