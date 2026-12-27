
cmake_minimum_required(VERSION 3.20)

project(OMASTRO_RESCUE)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(omastro_rescue WIN32
    main.cpp
)

target_link_libraries(omastro_rescue PRIVATE
    comctl32
    advapi32
    ole32
    oleaut32
    taskschd
    shell32
)
