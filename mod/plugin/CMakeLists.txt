cmake_minimum_required(VERSION 3.21)
project(CarLink CXX)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Headers of the installed ViceHook, 0.33.0. The import library is from 0.27.0: every call used here is in it.
set(SDK "${CMAKE_SOURCE_DIR}/../sdk/vicehook-0.33.0")
foreach(target CarLink CarLinkTest CarLinkSim CarLinkStory)  # CarLinkTest: the same mod, driven by test/feed.inl in the simulator
  add_library(${target} SHARED src/plugin.cpp)
  set_target_properties(${target} PROPERTIES SUFFIX ".asi")
  target_include_directories(${target} PRIVATE "${SDK}/inc")
  target_link_libraries(${target} PRIVATE "${SDK}/lib/ViceHook.lib")
  target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
endforeach()
target_compile_definitions(CarLinkTest PRIVATE CARLINK_TEST)
target_compile_definitions(CarLinkSim PRIVATE CARLINK_SIM)  # differs only in the name of its shared memory
target_compile_definitions(CarLinkStory PRIVATE CARLINK_SIM CARLINK_FAKES)  # the same, with a pretend story, money and training
add_subdirectory("${SDK}/sim" vhsim-build)
