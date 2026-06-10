cmake_minimum_required(VERSION 3.16)
project(openwild CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(openwild src/main.cpp)
target_include_directories(openwild PRIVATE src)

if(MSVC)
  target_compile_options(openwild PRIVATE /W4)
else()
  target_compile_options(openwild PRIVATE -Wall -Wextra)
endif()

# Run the game from the build dir with assets resolved.
add_custom_command(TARGET openwild POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:openwild>/assets)

enable_testing()
add_test(NAME demo COMMAND openwild --demo)
