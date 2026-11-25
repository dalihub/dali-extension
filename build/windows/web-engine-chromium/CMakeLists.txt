cmake_minimum_required(VERSION 3.16)

project(dali3-web-engine-chromium-plugin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(dali3-core CONFIG REQUIRED)
find_package(dali3-adaptor CONFIG REQUIRED)

set(PLUGIN_WINDOWS_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../dali-extension/web-engine-chromium/windows")
add_library(${PROJECT_NAME} SHARED
  ${PLUGIN_WINDOWS_DIR}/internal/web-engine-chromium-plugin.cpp
)
target_compile_options(${PROJECT_NAME} PRIVATE /W3 /vmg /utf-8 /wd4251 /wd4275)
target_link_libraries(${PROJECT_NAME} PRIVATE
  dali3-core::dali3-core
  dali3-adaptor::dali3-adaptor
)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)
install(FILES $<TARGET_PDB_FILE:${PROJECT_NAME}> DESTINATION bin CONFIGURATIONS Debug)

option(DALI_CHROMIUM_BUILD_PLUGIN_TESTS "Build the installed Windows Chromium plugin loader test" OFF)
if(DALI_CHROMIUM_BUILD_PLUGIN_TESTS)
  enable_testing()
  add_executable(chromium-plugin-test ../tests/chromium-plugin-test.cpp)
  # Keep the test process away from the build-tree DLL so it exercises the installed copy.
  set_target_properties(chromium-plugin-test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tests")
  target_compile_options(chromium-plugin-test PRIVATE /W3 /vmg /utf-8 /wd4251 /wd4275)
  target_link_libraries(chromium-plugin-test PRIVATE dali3-core::dali3-core dali3-adaptor::dali3-adaptor)
  add_test(NAME chromium-installed-plugin COMMAND chromium-plugin-test
    "${CMAKE_INSTALL_PREFIX}/bin/$<TARGET_FILE_NAME:${PROJECT_NAME}>"
    WORKING_DIRECTORY "$<TARGET_FILE_DIR:chromium-plugin-test>"
  )
endif()
