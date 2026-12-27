
cmake_minimum_required(VERSION 3.20)

project(OMASTRO_RESCUE LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(OMASTRO_RESCUE WIN32
    main.cpp
)

target_compile_definitions(OMASTRO_RESCUE PRIVATE
    UNICODE
    _UNICODE
)

target_link_libraries(OMASTRO_RESCUE PRIVATE
    comctl32
    advapi32
    ole32
    oleaut32
    shell32
)
