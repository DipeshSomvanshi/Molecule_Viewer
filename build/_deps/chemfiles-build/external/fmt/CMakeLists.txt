cmake_minimum_required(VERSION 3.16)

project(chemfiles-fmt CXX)

add_library(chemfiles_fmt OBJECT
    "src/format.cc"
)

target_compile_features(chemfiles_fmt PUBLIC cxx_std_11)
target_include_directories(chemfiles_fmt PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)

set_target_properties(chemfiles_fmt PROPERTIES
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)
