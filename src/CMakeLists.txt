add_executable(dltun)
target_sources(dltun
    PRIVATE
        dltun.cpp
)

target_link_libraries(dltun
    PRIVATE
        DLLib
        spdlog::spdlog
)

target_compile_options(dltun PRIVATE -Wall -Wextra)