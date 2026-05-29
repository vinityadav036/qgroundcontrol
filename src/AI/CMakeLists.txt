# ============================================================================
# AI Module
# ============================================================================

find_package(OpenCV REQUIRED COMPONENTS core imgproc dnn)

add_library(QGCAI STATIC
    AIManager.h
    AIManager.cc
    AIBackend.h
    ONNXBackend.h
    ONNXBackend.cc
    DetectionTypes.h
)

set_target_properties(QGCAI PROPERTIES AUTOMOC ON)

target_include_directories(QGCAI PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}
    /opt/onnxruntime/include
)

target_link_directories(QGCAI PRIVATE 
    /opt/onnxruntime/lib
)

target_link_libraries(QGCAI PRIVATE 
    Qt6::Core
    Qt6::Concurrent
    opencv_core 
    opencv_imgproc 
    opencv_dnn
    onnxruntime
)

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE QGCAI)

