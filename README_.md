# basic information for you sir
/*qgroundcontrol/src/AI/detect.py is my project which i used for detecting vehicles in video feed
which is now integrated in qgroundcontrol that is i am trying to run this on android device but it is not working. */

# QGroundControl (QGC) - Next-Generation Ground Control Station with Embedded AI

QGroundControl is a state-of-the-art, cross-platform Ground Control Station (GCS) for unmanned autonomous vehicles (UAVs). It provides fully-featured flight control, mission planning, and parameters setup for MAVLink-compatible autopilots (such as PX4 and ArduPilot). 

This fork introduces an **embedded AI object detection backend (YOLOv8)** using ONNX Runtime, integrated with high-performance video pipelines and unified platform configuration layers for Linux Desktop and Android builds.

---

## 🛠 Core Architecture Overview

```mermaid
graph TD
    A[QGC Executable] --> B[QGC Modules]
    A --> C[QGCAI Subsystem]
    B --> D[Fact System]
    B --> E[MAVLink Comms Engine]
    B --> F[QML Front-End UI]
    C --> G[ONNX Runtime Backend]
    C --> H[GStreamer Interceptor]
    C --> I[QML Overlay Compositor]
```

### 1. Fact System
The fundamental parameter and state management layer (`src/FactSystem/Fact.h`). It binds vehicle configuration metadata and real-time parameters directly to QML front-end widgets via robust property bindings.

### 2. Vehicle & Autopilot Plugins
The abstraction layer that allows QGroundControl to support multiple autopilot firmwares. Specialized classes (`src/Vehicle/Vehicle.h` and `src/FirmwarePlugin/FirmwarePlugin.h`) tailor the user interface based on whether the active vehicle runs PX4 or ArduPilot.

### 3. Comms Engine & MAVLink
Manages serial, UDP, TCP, and Bluetooth links with the hardware. Handles message serialization and dialect-specific parsing (`src/MAVLink`).

### 4. QML/Quick User Interface
The dynamic presentation layer. Includes standard maps, telemetry widgets, FlyView controllers, and customized styling settings.

---

## 🧠 Embedded AI Subsystem (`QGCAI`)

The `QGCAI` module is built as a modular `STATIC` library inside `src/AI/CMakeLists.txt`. It executes real-time inference on video streams (intercepting decoding frames on both GStreamer and UVC pipelines) using a packaged **YOLOv8n** ONNX model.

### 1. Unified Model Path Discovery
To maintain a single, uniform codebase across Linux and Android without hardcoding absolute paths, `AIManager` implements a multi-stage fallback lookup inside `AIManager::init()`:

> [!NOTE]
> All static resources bundled in the `QGCAI` library are programmatically registered at runtime using `Q_INIT_RESOURCE(qgc_ai)`.

*   **On Android:**
    1. The model file is automatically bundled into the APK via the Qt Resource System (`:/ai/yolov8n.onnx`).
    2. At launch, `AIManager` extracts the file to the writable application sandbox directory (`QStandardPaths::AppDataLocation`).
    3. The ONNX Runtime backend initializes by reading from the extracted filesystem path.
*   **On Linux Desktop:**
    1. **Stage 1 (Development Workspace):** Looks up relative to the application's executable path (`applicationDirPath + "/../../AI/yolov8n.onnx"`).
    2. **Stage 2 (App Folder):** Checks for models co-located in the app folder (`applicationDirPath + "/AI/yolov8n.onnx"`).
    3. **Stage 3 (Legacy/Dev absolute):** Falls back to absolute dev path (`/home/vinit/qgroundcontrol/AI/yolov8n.onnx`).
    4. **Stage 4 (Auto-Extraction):** If not found in any local path, extracts the bundled QRC resource (`:/ai/yolov8n.onnx`) into `AppDataLocation` and initializes from there.

---

## 📺 Video & AI Bounding Box Compositing

### The Android Rendering Problem
On Android devices, Qt's standard QML `VideoOutput` composites hardware-accelerated video frames using zero-copy pipelines (such as `AHardwareBuffer` or external OpenGL textures). These frames are sent directly to the hardware composer (SurfaceFlinger) and are drawn on a separate hardware overlay. 

This causes the video stream to override normal QML z-ordering, rendering sibling visual layers (telemetry HUDs, AI bounding boxes, and crosshairs) completely invisible beneath the live feed.

### The Solution: FBO Offscreen Texture Composition
To force identical cross-platform compositing behavior, offscreen layer composition is explicitly enabled on the parent layout nodes for both RTSP/GStreamer streams and UVC/USB cameras:

```qml
// Applied to FlightDisplayViewVideoOutput.qml & FlightDisplayViewUVC.qml
Item {
    id: rootItem
    layer.enabled: true  // Forces entire branch to render into an offscreen FBO
    
    VideoOutput {
        id: videoOutput
        anchors.fill: parent
    }
    
    AIDetectionOverlay {
        anchors.fill: parent
    }
}
```

By enabling `layer.enabled: true`, the QML scene graph renders both the camera feed and overlays into a single offscreen Framebuffer Object (FBO) before passing it to the graphics pipeline. This guarantees overlays remain visible on top of video frames on all hardware.

---

## 🔧 Android CMake DBus Bypass Architecture

### The Problem
The default Qt SDK for Android does **not** include the `Qt6DBus` module. However, several common cross-platform dependencies (most notably the `qtkeychain` module used for credential storage) automatically request the D-Bus module when configuring on UNIX-like environments (since Android returns `TRUE` for `UNIX` checks). 

This triggers configuration failures:
```text
CMake Error: Qt6_FOUND is FALSE because Qt6DBusConfig.cmake is missing in android_arm64_v8a/
```

### The Solution: Root CMake Interceptor Macro
To resolve this without maintaining separate codebases or hacking third-party libraries, we introduced an automatic D-Bus interceptor macro at the top of QGroundControl's root `CMakeLists.txt`:

```cmake
macro(find_package)
    if(ANDROID)
        if("${ARGV0}" STREQUAL "Qt6DBus")
            message(STATUS "Android build: Bypassing search for Qt6DBus.")
            set(Qt6DBus_FOUND TRUE)
            if(NOT TARGET Qt6::DBus)
                add_library(Qt6::DBus INTERFACE IMPORTED)
            endif()
        elseif("${ARGV0}" STREQUAL "Qt6" AND "DBus" IN_LIST ARGN)
            message(STATUS "Android build: Stripping DBus component from Qt6 search.")
            set(FP_ARGS "${ARGN}")
            list(REMOVE_ITEM FP_ARGS "DBus")
            _find_package(Qt6 ${FP_ARGS})
            set(Qt6DBus_FOUND TRUE)
            set(Qt6_DBus_FOUND TRUE)
            if(NOT TARGET Qt6::DBus)
                add_library(Qt6::DBus INTERFACE IMPORTED)
            endif()
        else()
            _find_package(${ARGV})
        endif()
    else()
        _find_package(${ARGV})
    endif()
endmacro()
```

*   **Linux Desktop:** The macro is completely ignored, and native Linux D-Bus links work normally.
*   **Android:** Intercepts both direct `find_package(Qt6DBus)` calls and component-based `find_package(Qt6 COMPONENTS ... DBus)` searches. It strips DBus from the required Qt 6 component lists and generates a dummy imported interface target `Qt6::DBus`. Any subsequent `target_link_libraries` references to DBus succeed immediately without compiler or linker issues.

---

## 🔩 Android RCC Zstandard (zstd) Compression Bypass

### The Problem
During Android compilation, the project links compiled Qt resources (`.qrc`) built by the host machine's Resource Compiler (`rcc`). Modern host `rcc` compilers default to using **Zstandard (zstd)** compression to shrink resource sizes. 

However, because the target Android Qt library (`android_arm64_v8a`) is compiled **without** `zstd` support, this creates a mismatch: the host compiles the resources with Zstd signatures, but the target Android build cannot resolve the decompression routines, causing linker errors:
```text
ld.lld: error: undefined symbol: qt_resourceFeatureZstd
```

### The Solution: Global RCC Compression Override
To resolve this cross-compilation mismatch without manually modifying all the `.qrc` declarations and `qt_add_resources` calls across QGroundControl's extensive module directories, we injected a global compression override inside the root `CMakeLists.txt`:

```cmake
# Force all RCC calls to use zlib compression instead of Zstandard (zstd) on Android
if(ANDROID)
    message(STATUS "Android build: Overriding RCC compression to use zlib (disabling Zstandard).")
    set(CMAKE_AUTORCC_OPTIONS "--compress-algo" "zlib")
    
    function(qt_add_resources target name)
        _qt_add_resources(${target} ${name} ${ARGN} OPTIONS "--compress-algo" "zlib")
    endfunction()
endif()
```

*   **Linux Desktop:** Resource compression settings remain untouched, taking full advantage of any native host `zstd` optimization.
*   **Android:** Both CMake-managed `AUTORCC` targets (like the main `qgcresources.qrc` and QML module compiled resources) and explicitly declared `qt_add_resources` commands (like APM and PX4 offline firmware parameter definition `.json` resources) are forced to compile using `zlib` compression. The linker error is completely avoided.

---

## 🚀 Build & Verification Guide

### 1. Build for Linux Desktop
Configure and compile the application in release mode:
```bash
# Clean previous build cache
rm -rf build/
# Configure
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
# Build
cmake --build build --target QGroundControl
```

### 2. Build for Android (arm64-v8a)
Configure and compile using the Android NDK (update directories to match your local paths):
```bash
# Clean previous build cache
rm -rf build_android/
# Configure with Android SDK and NDK
cmake -B build_android -S . \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-26 \
  -DCMAKE_PREFIX_PATH=$HOME/Qt/6.10.3/android_arm64_v8a
# Build
cmake --build build_android --target QGroundControl
```

### 3. Model Extraction and Verification
Verify successful model extraction by running the application and checking the standard console traces or Android `logcat` logs:
```bash
adb logcat | grep -i AIManager
```

#### Expected Log Sequence:
```text
[AIManager] Android ONNX extraction target path: /data/user/0/org.mavlink.qgroundcontrol/files/yolov8n.onnx
[AIManager] Extraction needed. Copying from QRC resource ':/ai/yolov8n.onnx'...
[AIManager] Extraction SUCCESS. Permissions set.
[AIManager] Final ONNX model path chosen for backend load: /data/user/0/org.mavlink.qgroundcontrol/files/yolov8n.onnx
[AIManager] AI Backend initialized successfully.
```

#### Diagnostic Visual Overlays:
To aid in quick visual composition verification on live feeds, two debug layers are enabled by default on video components:
1.  **Red Overlay Test:** A semi-transparent red screen overlay (`Qt.rgba(1, 0, 0, 0.25)`) confirming offscreen FBO layout composition.
2.  **Aiming Crosshair:** A large $120\times120$ pixel bright lime-green crosshair positioned in the exact center of the video component, layered at a `z` order of `999999`.

---

## 🎨 Development & Style Guide
Ensure all contributions adhere to standard codebase rules outlined in `AGENTS.md` and `CODING_STYLE.md`:
*   Keep edits minimal, focused, and machine-reviewable.
*   Avoid adding raw UI styling rules in application code; utilize standard definitions provided by QGC controls.
*   Match naming conventions and formatting profiles enforced by the `.pre-commit-config.yaml` linters.
