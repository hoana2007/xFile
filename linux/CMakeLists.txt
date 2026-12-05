cmake_minimum_required(VERSION 3.16)
project(xFileLinux VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)

add_executable(xFile main.cpp)
target_compile_options(xFile PRIVATE -Wall -Wextra)
target_link_libraries(xFile PRIVATE PkgConfig::GTK3)

install(TARGETS xFile RUNTIME DESTINATION bin)
