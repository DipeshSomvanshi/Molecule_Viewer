cmake_minimum_required(VERSION 3.16)

project(chemfiles_pugixml VERSION 1.14 LANGUAGES CXX)

add_library(chemfiles_pugixml OBJECT
    "src/pugixml.cpp"
)

target_compile_features(chemfiles_pugixml PUBLIC cxx_std_11)
target_include_directories(chemfiles_pugixml PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
)

set_target_properties(chemfiles_pugixml PROPERTIES
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)
