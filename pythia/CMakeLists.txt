cmake_minimum_required(VERSION 3.20)
project(OddGeant4Simulation
  VERSION 1.0
  LANGUAGES CXX
)

# The checked-out ACTS revision uses C++23.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ACTS Examples targets are build-only targets, so build them from the local
# ACTS checkout instead of trying to find them in an installed Acts package.
set(ACTS_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../acts/acts" CACHE PATH
    "Path to the ACTS source checkout")
if(NOT EXISTS "${ACTS_SOURCE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR
    "ACTS source not found at '${ACTS_SOURCE_DIR}'. Clone ACTS into ../acts/acts "
    "or configure with -DACTS_SOURCE_DIR=/path/to/acts.")
endif()

set(ACTS_BUILD_PLUGIN_DD4HEP ON CACHE BOOL "" FORCE)
set(ACTS_BUILD_FATRAS OFF CACHE BOOL "" FORCE)
set(ACTS_BUILD_ODD ON CACHE BOOL "" FORCE)
set(ACTS_BUILD_EXAMPLES ON CACHE BOOL "" FORCE)
set(ACTS_BUILD_EXAMPLES_DD4HEP ON CACHE BOOL "" FORCE)
set(ACTS_BUILD_EXAMPLES_PYTHIA8 ON CACHE BOOL "" FORCE)
set(ACTS_BUILD_EXAMPLES_ROOT ON CACHE BOOL "" FORCE)
set(ACTS_BUILD_UNITTESTS OFF CACHE BOOL "" FORCE)
set(ACTS_BUILD_INTEGRATIONTESTS OFF CACHE BOOL "" FORCE)
set(ACTS_BUILD_EXAMPLES_UNITTESTS OFF CACHE BOOL "" FORCE)
set(ACTS_BUILD_PYTHON_BINDINGS OFF CACHE BOOL "" FORCE)
set(ACTS_BUILD_ANALYSIS_APPS OFF CACHE BOOL "" FORCE)
set(ACTS_BUILD_EXAMPLES_GEANT4 ON CACHE BOOL "" FORCE)
set(DD4HEP_SETUP_GEANT4_TARGETS ON CACHE BOOL "" FORCE)

find_package(Geant4 REQUIRED)

add_subdirectory("${ACTS_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/acts")

# DD4hep forwards Geant4_CXX_FLAGS through Geant4::Interface. The Geant4
# package was built with C++17, so this adds -std=c++17 after ACTS's required
# -std=c++23 and makes the Geant4 ACTS plugin compile with the wrong standard.
# Keep Geant4's other compile flags but let ACTS's CXX_STANDARD select C++23.
if(TARGET Geant4::Interface)
  get_target_property(_acts_geant4_interface_options
    Geant4::Interface INTERFACE_COMPILE_OPTIONS)
  if(_acts_geant4_interface_options)
    list(REMOVE_ITEM _acts_geant4_interface_options "-std=c++17")
    set_property(TARGET Geant4::Interface PROPERTY INTERFACE_COMPILE_OPTIONS
      "${_acts_geant4_interface_options}")
  endif()
endif()

add_executable(
  OddGeant4Simulation  
  OddGeant4Simulation.cc 
  visualization/Geant4VisualizationRunAction.cpp
  )

# The ODD factory library needs its generated .components index to be visible
# to DD4hep at runtime. Building only this executable must generate that index.
if(TARGET Components_OpenDataDetector)
  add_dependencies(OddGeant4Simulation Components_OpenDataDetector)
endif()

target_link_libraries(OddGeant4Simulation
  PRIVATE
    Acts::Core
    Acts::PluginDD4hep
    Acts::PluginRoot

    # ACTS Examples targets
    ActsExamplesGeant4
    ActsExamplesFramework
    ActsExamplesDetectorDD4hep
    ActsExamplesGeneratorsPythia8
    ActsExamplesIoCsv
    ActsExamplesIoRoot
    ActsExamplesIoHepMC3

    Geant4::G4vis_management
    Geant4::G4OpenGL
)

# Compiler warnings
target_compile_options(OddGeant4Simulation PRIVATE
  -Wall
  -Wextra
  -Wpedantic
)

# Output directory
set_target_properties(OddGeant4Simulation PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
