project(dev_sandbox)

set(SRC
  main.cpp
  imgui_renderer.cpp
  imgui_renderer.hpp
)

if (PLATFORM_MAC)
  # Metal language support. dev_sandbox is its only CMake consumer: iOS compiles
  # the same libs/shaders/Metal/*.metal via xcode/omim.xcworkspace.
  list(APPEND CMAKE_MODULE_PATH ${OMIM_ROOT}/3party/CMake-MetalShaderSupport/cmake)
  include(CheckLanguage)
  include(MetalShaderSupport)

  # The Metal compiler lives in an on-demand cryptex mount whose path suffix changes on
  # every remount, so a cached path goes dead. check_language() skips detection while the
  # variable is set (NOTFOUND included), and enable_language() would reuse the dead path
  # recorded in the info file, which upstream re-resolves only at an unchanged version.
  if (NOT EXISTS "${CMAKE_Metal_COMPILER}")
    unset(CMAKE_Metal_COMPILER CACHE)
    file(REMOVE "${CMAKE_PLATFORM_INFO_DIR}/CMakeMetalCompiler.cmake")
  endif()
  check_language(Metal)

  if (NOT CMAKE_Metal_COMPILER)
    # The shaders target below would still be generated, but with unexpanded rule
    # placeholders that fail the build with a cryptic message.
    message(WARNING "Skipping dev_sandbox: no Metal toolchain."
                    " Install it with: xcodebuild -downloadComponent MetalToolchain")
    return()
  endif()
  enable_language(Metal)

  append(SRC
    main.mm
    ../iphone/Maps/Classes/MetalContextFactory.h
    ../iphone/Maps/Classes/MetalContextFactory.mm
  )

  file(GLOB_RECURSE SHADER_SOURCES_FILES ${OMIM_ROOT}/libs/shaders/Metal/*.metal)
  add_metal_shader_library(shaders_metal
    ${SHADER_SOURCES_FILES}
  )
endif()

if (${PLATFORM_LINUX})
  append(SRC
    main_linux.cpp
  )
endif()

omim_add_executable(${PROJECT_NAME} MACOSX_BUNDLE ${SRC})

target_link_libraries(${PROJECT_NAME}
  PUBLIC
    drape
  PRIVATE
    base
    coding
    drape_frontend
    map
    platform
    shaders
)

target_link_libraries(${PROJECT_NAME}
  PRIVATE
    gflags::gflags
    glfw
    imgui
)

# Installing Vulkan SDK is optional, however without it Vulkan dynamic libraries
# should be discovered via system paths and validation layers may not be available
find_package(Vulkan QUIET)
if (Vulkan_FOUND)
  message(STATUS "Vulkan found")
  target_link_libraries(${PROJECT_NAME} PRIVATE Vulkan::Vulkan)
endif()

if(PLATFORM_MAC)
  target_embed_metal_shader_libraries(${PROJECT_NAME} shaders_metal)
endif()

target_compile_definitions(${PROJECT_NAME} PUBLIC GL_SILENCE_DEPRECATION)
if (PLATFORM_MAC)
  set_target_properties(${PROJECT_NAME} PROPERTIES XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES)
endif()

if (PLATFORM_LINUX)
  target_compile_definitions(${PROJECT_NAME} PRIVATE VK_USE_PLATFORM_XLIB_KHR)
endif()

target_include_directories(${PROJECT_NAME} PUBLIC ${OMIM_ROOT}/3party/glfw/include)
target_include_directories(${PROJECT_NAME} PUBLIC ${OMIM_ROOT}/3party/imgui)

set(BUNDLE_NAME "DevSandbox")
set(BUNDLE_DISPLAY_NAME "Developer Render Sandbox")

set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME ${BUNDLE_NAME})

set(BUNDLE_EXECUTABLE ${BUNDLE_NAME})

set(BUNDLE_FOLDER ${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/${BUNDLE_NAME}.app)
set(RESOURCES_FOLDER ${BUNDLE_FOLDER}/Contents/Resources)
set(DATA_DIR ${OMIM_ROOT}/data)

execute_process(
  COMMAND mkdir -p ${RESOURCES_FOLDER}
)

function(copy_resources)
  foreach(file ${ARGN})
    execute_process(
      COMMAND cp -r ${DATA_DIR}/${file} ${RESOURCES_FOLDER}
    )
  endforeach()
endfunction()

copy_resources(
  fonts
  symbols
  countries-strings
  vulkan_shaders

  categories.txt
  classificator.txt
  colors.txt
  countries.txt
  drules_proto_default_light.bin
  drules_proto_default_dark.bin
  drules_proto_outdoors_light.bin
  drules_proto_outdoors_dark.bin
  drules_proto_walking_light.bin
  drules_proto_walking_outdoor_light.bin
  drules_proto_walking_dark.bin
  drules_proto_walking_outdoor_dark.bin
  drules_proto_cycling_light.bin
  drules_proto_cycling_outdoor_light.bin
  drules_proto_cycling_dark.bin
  drules_proto_cycling_outdoor_dark.bin
  drules_proto_driving_light.bin
  drules_proto_driving_outdoor_light.bin
  drules_proto_driving_dark.bin
  drules_proto_driving_outdoor_dark.bin
  drules_proto_public-transport_light.bin
  drules_proto_public-transport_outdoor_light.bin
  drules_proto_public-transport_dark.bin
  drules_proto_public-transport_outdoor_dark.bin
  drules_proto_vehicle_light.bin
  drules_proto_vehicle_dark.bin
  editor.config
  packed_polygons.bin
  patterns.txt
  transit_colors.txt
  types.txt
  World.mwm
  WorldCoasts.mwm
)

if (NOT PLATFORM_LINUX)
  # On Linux, ICU data is loaded from the shared library.
  copy_resources(icudt75l.dat)
endif()
