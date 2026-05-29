# ----------------------------------------------------------------------------
# QGroundControl Linux Platform Configuration
# ----------------------------------------------------------------------------

if(NOT LINUX)
    message(FATAL_ERROR "QGC: Invalid Platform: Linux.cmake included but platform is not Linux")
endif()

# ----------------------------------------------------------------------------
# Linux-Specific Definitions
# ----------------------------------------------------------------------------
target_compile_definitions(${CMAKE_PROJECT_NAME}
    PRIVATE
        _GNU_SOURCE
)

# ----------------------------------------------------------------------------
# Linux Desktop Integration
# ----------------------------------------------------------------------------
# Desktop entry and icon files are handled by the install scripts
# See cmake/install/CreateAppImage.cmake for AppImage-specific configuration

# ----------------------------------------------------------------------------
# ONNX Runtime Integration
# ----------------------------------------------------------------------------
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE /opt/onnxruntime/include)
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE /opt/onnxruntime/lib)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE onnxruntime)

message(STATUS "QGC: Linux platform configuration applied")
