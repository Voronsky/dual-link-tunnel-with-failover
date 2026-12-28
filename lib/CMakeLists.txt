add_library(DLLib)
target_sources(DLLib
    PRIVATE
        DLLib.cpp
    PUBLIC
        FILE_SET HEADERS
        FILES
            DLLib.h
)

target_link_libraries(DLLib
    PRIVATE
        spdlog::spdlog
)

# Anything linking against DLL lib needs to use C++17 at the least
target_compile_features(DLLib PUBLIC cxx_std_17)

# Make sure the object lib is compiled with these flags
target_compile_options(DLLib PRIVATE -Wall -Wextra)