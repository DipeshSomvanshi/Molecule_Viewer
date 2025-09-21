cmake_minimum_required(VERSION 3.21)
project(magview LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)

# -------- Corrade --------
set(CORRADE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CORRADE_BUILD_DEPRECATED OFF CACHE BOOL "" FORCE)
set(CORRADE_BUILD_STATIC OFF CACHE BOOL "" FORCE)
set(CORRADE_WITH_UTILITY ON CACHE BOOL "" FORCE)
set(CORRADE_WITH_PLUGINMANAGER ON CACHE BOOL "" FORCE)
FetchContent_Declare(corrade
  GIT_REPOSITORY https://github.com/mosra/corrade.git
  GIT_TAG master)
FetchContent_GetProperties(corrade)
if(NOT corrade_POPULATED)
  FetchContent_Populate(corrade)
  add_subdirectory(${corrade_SOURCE_DIR} ${corrade_BINARY_DIR})
endif()

# -------- GLFW (for Magnum::GlfwApplication) --------
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.3.8)
FetchContent_GetProperties(glfw)
if(NOT glfw_POPULATED)
  FetchContent_Populate(glfw)
  add_subdirectory(${glfw_SOURCE_DIR} ${glfw_BINARY_DIR})
endif()

# -------- Magnum --------
set(MAGNUM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MAGNUM_WITH_GL ON CACHE BOOL "" FORCE)
set(MAGNUM_WITH_SHADERS ON CACHE BOOL "" FORCE)
set(MAGNUM_WITH_MESHTOOLS ON CACHE BOOL "" FORCE)
set(MAGNUM_WITH_PRIMITIVES ON CACHE BOOL "" FORCE)
set(MAGNUM_WITH_TRADE ON CACHE BOOL "" FORCE)
set(MAGNUM_WITH_GLFWAPPLICATION ON CACHE BOOL "" FORCE)
FetchContent_Declare(magnum
  GIT_REPOSITORY https://github.com/mosra/magnum.git
  GIT_TAG master)
FetchContent_GetProperties(magnum)
if(NOT magnum_POPULATED)
  FetchContent_Populate(magnum)
  add_subdirectory(${magnum_SOURCE_DIR} ${magnum_BINARY_DIR})
endif()

# -------- ImGui --------
FetchContent_Declare(imgui 
  GIT_REPOSITORY https://github.com/ocornut/imgui.git 
  GIT_TAG docking)
FetchContent_MakeAvailable(imgui)

# Set ImGui variables that Magnum Integration expects
set(IMGUI_DIR ${imgui_SOURCE_DIR})
set(ImGui_INCLUDE_DIR ${imgui_SOURCE_DIR})
set(ImGui_SOURCES 
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp)

# -------- Magnum Integration (ImGui bridge) --------
set(MAGNUM_WITH_IMGUI ON CACHE BOOL "" FORCE)
FetchContent_Declare(magnum_integration
  GIT_REPOSITORY https://github.com/mosra/magnum-integration.git
  GIT_TAG master)
FetchContent_GetProperties(magnum_integration)
if(NOT magnum_integration_POPULATED)
  FetchContent_Populate(magnum_integration)
  add_subdirectory(${magnum_integration_SOURCE_DIR} ${magnum_integration_BINARY_DIR})
endif()

# -------- Chemfiles --------
set(CHFL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CHFL_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CHFL_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(CHFL_BUILD_DOXYGEN OFF CACHE BOOL "" FORCE)
set(CHFL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(chemfiles
  GIT_REPOSITORY https://github.com/chemfiles/chemfiles.git
  GIT_TAG master)
FetchContent_GetProperties(chemfiles)
if(NOT chemfiles_POPULATED)
  FetchContent_Populate(chemfiles)
  add_subdirectory(${chemfiles_SOURCE_DIR} ${chemfiles_BINARY_DIR})
endif()

# -------- App --------
add_executable(magview 
    main.cpp
    MoleculeViewer.cpp
    Rendering.cpp
    CropSystem.cpp
    EventHandlers.cpp
    FileIO.cpp
    Skybox.cpp
)

# Add include directory for headers
target_include_directories(magview PRIVATE .)

target_link_libraries(magview PRIVATE
  Magnum::GlfwApplication
  Magnum::GL
  Magnum::Shaders
  Magnum::MeshTools
  Magnum::Primitives
  Magnum::Trade
  MagnumIntegration::ImGui
  chemfiles
  $<$<PLATFORM_ID:Windows>:Comdlg32>
)