cmake_minimum_required(VERSION 3.13)
project(FileSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_library(filesystem
  src/access_control.cpp
  src/block_allocator.cpp
  src/block_mapper.cpp
  src/command_shell.cpp
  src/directory.cpp
  src/directory_store.cpp
  src/disk.cpp
  src/file.cpp
  src/file_service.cpp
  src/filesystem.cpp
  src/filesystem_namespace.cpp
  src/inode_allocator.cpp
  src/path_resolver.cpp
  src/session.cpp
  src/user.cpp
  src/user_manager.cpp
  src/volume_manager.cpp
)
target_include_directories(filesystem PUBLIC include)

add_executable(FileSystem main.cpp)
target_link_libraries(FileSystem PRIVATE filesystem)

include(CTest)
if(BUILD_TESTING)
  set(CPP_TEST_TARGETS
    test_maxlength
    test_maxdisk
    test_alloc
    test_link
    test_sparse_read
    test_inode_alloc
    test_volume_init
    test_compat_api
  )

  foreach(test_target IN LISTS CPP_TEST_TARGETS)
    add_executable(${test_target} test/${test_target}.cpp)
    target_link_libraries(${test_target} PRIVATE filesystem)
    add_test(
      NAME cpp_${test_target}
      COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/run_cpp_test.sh $<TARGET_FILE:${test_target}>
    )
    set_tests_properties(cpp_${test_target} PROPERTIES TIMEOUT 120)
  endforeach()

  add_test(
    NAME black_box_suite
    COMMAND
      ${CMAKE_COMMAND} -E env
      BUILD_DIR=${CMAKE_BINARY_DIR}
      LOG_DIR=${CMAKE_BINARY_DIR}/test-logs
      bash ${CMAKE_SOURCE_DIR}/scripts/run_all_tests.sh
  )
  set_tests_properties(black_box_suite PROPERTIES TIMEOUT 180)
endif()
