# ============================================================================
# AI Module
# ============================================================================

find_package(OpenCV REQUIRED)

target_sources(${CMAKE_PROJECT_NAME}
    PRIVATE
        AIManager.h
        AIManager.cc
        AIBackend.h
        ONNXBackend.h
        ONNXBackend.cc
        DetectionTypes.h
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ${OpenCV_LIBS})

