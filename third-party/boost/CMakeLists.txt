include(FetchContent)

set(boost_modules
    algorithm
    any
    array
    assert
    atomic
    bind
    chrono
    concept_check
    config
    container
    container_hash
    conversion
    core
    date_time
    describe
    detail
    endian
    exception
    function
    function_types
    functional
    fusion
    hash2
    integer
    intrusive
    io
    iterator
    lexical_cast
    locale
    move
    numeric_conversion
    mp11
    mpl
    optional
    phoenix
    pool
    predef
    preprocessor
    program_options
    proto
    range
    ratio
    regex
    smart_ptr
    spirit
    static_assert
    system
    test
    thread
    throw_exception
    tokenizer
    tuple
    type_index
    type_traits
    typeof
    unordered
    utility
    variant
    variant2
    winapi
)

set(boost_include_dirs)

foreach(boost_module IN LISTS boost_modules)
    set(boost_content_name "boost_${boost_module}")
    message(STATUS "Fetching Boost.${boost_module}...")

    FetchContent_Declare(
        ${boost_content_name}
        GIT_REPOSITORY "https://github.com/boostorg/${boost_module}.git"
        GIT_TAG boost-1.88.0
        GIT_SHALLOW TRUE
        GIT_SUBMODULES ""
    )

    FetchContent_GetProperties(${boost_content_name})
    if(NOT ${boost_content_name}_POPULATED)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(${boost_content_name})
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
    endif()

    list(APPEND boost_include_dirs "${${boost_content_name}_SOURCE_DIR}/include")
endforeach()

add_library(boost-headers INTERFACE)
add_library(Boost::headers ALIAS boost-headers)

target_include_directories(boost-headers SYSTEM INTERFACE ${boost_include_dirs})

add_library(boost-program-options
    "${boost_program_options_SOURCE_DIR}/src/cmdline.cpp"
    "${boost_program_options_SOURCE_DIR}/src/config_file.cpp"
    "${boost_program_options_SOURCE_DIR}/src/convert.cpp"
    "${boost_program_options_SOURCE_DIR}/src/options_description.cpp"
    "${boost_program_options_SOURCE_DIR}/src/parsers.cpp"
    "${boost_program_options_SOURCE_DIR}/src/positional_options.cpp"
    "${boost_program_options_SOURCE_DIR}/src/split.cpp"
    "${boost_program_options_SOURCE_DIR}/src/utf8_codecvt_facet.cpp"
    "${boost_program_options_SOURCE_DIR}/src/value_semantic.cpp"
    "${boost_program_options_SOURCE_DIR}/src/variables_map.cpp"
    "${boost_program_options_SOURCE_DIR}/src/winmain.cpp"
)
add_library(Boost::program_options ALIAS boost-program-options)

target_link_libraries(boost-program-options PUBLIC Boost::headers)
target_compile_features(boost-program-options PUBLIC cxx_std_11)
target_compile_definitions(boost-program-options
    PUBLIC BOOST_PROGRAM_OPTIONS_NO_LIB
    PRIVATE BOOST_PROGRAM_OPTIONS_SOURCE
)

if(BUILD_SHARED_LIBS)
    target_compile_definitions(boost-program-options PUBLIC BOOST_PROGRAM_OPTIONS_DYN_LINK)
else()
    target_compile_definitions(boost-program-options PUBLIC BOOST_PROGRAM_OPTIONS_STATIC_LINK)
endif()
