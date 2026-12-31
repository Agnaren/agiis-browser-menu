cmake_minimum_required(VERSION 3.21)
project(CarLinkBridge C CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # nothing to install beside it
add_executable(CarLink src/main.cpp src/app.rc)
target_compile_definitions(CarLink PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_compile_options(CarLink PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /WX /utf-8 /guard:cf>)
target_link_options(CarLink PRIVATE /guard:cf)
target_link_libraries(CarLink PRIVATE ws2_32 iphlpapi secur32 crypt32 ncrypt bcrypt setupapi)
# The Flipper link and the live log, with the Flipper app's own logic: bridge/check.py runs it
add_executable(pocket_test pocket_test.cpp flipper_side.c)
target_compile_definitions(pocket_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_compile_options(pocket_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /WX /utf-8>)
target_link_libraries(pocket_test PRIVATE setupapi)
add_executable(qr_test EXCLUDE_FROM_ALL qr_test.cpp)
add_executable(internet_test EXCLUDE_FROM_ALL internet_test.cpp)
target_compile_definitions(internet_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_link_libraries(internet_test PRIVATE ws2_32 iphlpapi bcrypt)
# The app's files are inside the exe. Visual Studio doesn't see them change, nor headers when
# the build folder is under Temp, so both sources are touched every build.
add_custom_target(repack COMMAND ${CMAKE_COMMAND} -E touch "${CMAKE_SOURCE_DIR}/src/app.rc" "${CMAKE_SOURCE_DIR}/src/main.cpp")
add_dependencies(CarLink repack)
# Keep CarLink.exe as a build alias for existing tools and launches.
add_custom_command(TARGET CarLink POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:CarLink>" "$<TARGET_FILE_DIR:CarLink>/ViceLink.exe")
