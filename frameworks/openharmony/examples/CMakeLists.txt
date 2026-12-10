cmake_minimum_required(VERSION 3.20)
project(openharmony_elastic_chunk_ring CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Threads REQUIRED)

add_library(elastic_chunk_ring STATIC
  elastic_chunk_ring.cpp
  socket_disk_pipeline.cpp
)

target_include_directories(elastic_chunk_ring PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_options(elastic_chunk_ring PUBLIC
  -fno-exceptions
  -fno-rtti
  -Wall
  -Wextra
  -Wconversion
  -Wpedantic
  -Werror
)

target_link_libraries(elastic_chunk_ring PUBLIC
  Threads::Threads
)

add_executable(elastic_chunk_ring_demo
  elastic_chunk_ring_demo.cpp
)

target_link_libraries(elastic_chunk_ring_demo PRIVATE
  elastic_chunk_ring
)

if(ENABLE_SANITIZERS)
  target_compile_options(elastic_chunk_ring PUBLIC
    -g
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
    -fno-sanitize-recover=all
  )
  target_link_options(elastic_chunk_ring PUBLIC
    -fsanitize=address,undefined
    -fno-sanitize-recover=all
  )
endif()

enable_testing()
add_test(NAME elastic_chunk_ring_demo COMMAND elastic_chunk_ring_demo)
