cmake_minimum_required(VERSION 3.31)

project(tiny_llm LANGUAGES CXX) #CXX is c++

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON) #You want to nomally set this to ON, dont worry about OFF it can cause some bullshit

add_executable(main main.cpp)