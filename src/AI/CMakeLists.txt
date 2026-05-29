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
    qgc_ai.qrc
)

set_target_properties(QGCAI PROPERTIES AUTOMOC ON AUTORCC ON)

if(ANDROID)
    set(ONNX_INCLUDE_DIR "$ENV{HOME}/onnxruntime-android-1.21.0/headers")
    set(ONNX_LIB_DIR "$ENV{HOME}/onnxruntime-android-1.21.0/jni/arm64-v8a")
    set(ONNX_LIB "${ONNX_LIB_DIR}/libonnxruntime.so")
else()
    set(ONNX_INCLUDE_DIR "/opt/onnxruntime/include")
    set(ONNX_LIB_DIR "/opt/onnxruntime/lib")
    set(ONNX_LIB "onnxruntime")
endif()

target_include_directories(QGCAI PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${ONNX_INCLUDE_DIR}
)

if(NOT ANDROID)
    target_link_directories(QGCAI PRIVATE 
        ${ONNX_LIB_DIR}
    )
endif()

target_link_libraries(QGCAI PRIVATE 
    Qt6::Core
    Qt6::Concurrent
    opencv_core 
    opencv_imgproc 
    opencv_dnn
    ${ONNX_LIB}
)

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE QGCAI)

if(ANDROID)
    set_property(TARGET ${CMAKE_PROJECT_NAME} APPEND PROPERTY QT_ANDROID_EXTRA_LIBS "${ONNX_LIB}")
endif()
