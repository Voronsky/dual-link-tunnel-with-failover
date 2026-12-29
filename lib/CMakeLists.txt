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

# LinkManagement Library
add_library(LinkMgmt)
target_sources(LinkMgmt
    PRIVATE
        LinkManagement.cpp
    PUBLIC
        FILE_SET HEADERS
        FILES
            LinkManagement.h
)

target_link_libraries(LinkMgmt
    PRIVATE
        spdlog::spdlog
)

# Anything linking against DLL lib needs to use C++17 at the least
target_compile_features(DLLib PUBLIC cxx_std_17)
target_compile_features(LinkMgmt PUBLIC cxx_std_17)

# Make sure the object lib is compiled with these flags
target_compile_options(DLLib PRIVATE -Wall -Wextra)
target_compile_options(LinkMgmt PRIVATE -Wall -Wextra)