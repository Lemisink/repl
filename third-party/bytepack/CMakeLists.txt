include(FetchContent)

message(STATUS "Fetching BytePack...")
FetchContent_Declare(
    bytepack
    GIT_REPOSITORY https://github.com/farukeryilmaz/bytepack.git
    GIT_TAG v0.1.0
    GIT_SHALLOW TRUE
    GIT_SUBMODULES ""
    SYSTEM
)
FetchContent_MakeAvailable(bytepack)
