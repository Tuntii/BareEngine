cmake_minimum_required(VERSION 3.25)
project(BareEngine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_subdirectory(engine)
add_subdirectory(editor)