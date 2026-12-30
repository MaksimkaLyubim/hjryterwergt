
cmake_minimum_required(VERSION 3.16)

project(SkvizyGPT VERSION 3.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql)

include(FetchContent)

# ============================================================
# SKVIZYGPT PERFORMANCE SETTINGS
# ============================================================

set(SKVIZY_DEFAULT_GPU_LAYERS 6 CACHE STRING
    "Default number of model layers offloaded to GPU")

set(SKVIZY_DEFAULT_CPU_THREADS 6 CACHE STRING
    "Default CPU inference threads")

# ============================================================
# LLAMA.CPP CONFIGURATION
# ============================================================

set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TOOLS OFF CACHE BOOL "" FORCE)

set(GGML_CUDA OFF CACHE BOOL "" FORCE)

# AMD / Intel / NVIDIA Vulkan-compatible GPU support
set(GGML_VULKAN ON CACHE BOOL "" FORCE)

set(GGML_OPENCL OFF CACHE BOOL "" FORCE)
set(GGML_SYCL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    llama_cpp
    GIT_REPOSITORY https://github.com/ggml-org/llama.cpp.git
    GIT_TAG b13722
    GIT_SHALLOW TRUE
    # MSBuild otherwise maps src/llama.cpp and src/models/llama.cpp to the
    # same object-file name. Rename only the model registry translation unit;
    # src/CMakeLists.txt discovers model files with models/*.cpp.
    PATCH_COMMAND
        "${CMAKE_COMMAND}"
        "-DLLAMA_SOURCE_DIR=<SOURCE_DIR>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/PatchLlamaSource.cmake"
)

FetchContent_MakeAvailable(llama_cpp)

# FetchContent does not rerun PATCH_COMMAND when an older source tree is
# already populated in an existing build directory. Apply the same rename
# after target creation in that case and update the target source list.
set(_llama_legacy_model_source "${llama_cpp_SOURCE_DIR}/src/models/llama.cpp")
set(_llama_renamed_model_source "${llama_cpp_SOURCE_DIR}/src/models/llama-model-registry.cpp")
if(EXISTS "${_llama_legacy_model_source}" AND NOT EXISTS "${_llama_renamed_model_source}")
    file(RENAME "${_llama_legacy_model_source}" "${_llama_renamed_model_source}")
endif()
if(EXISTS "${_llama_renamed_model_source}" AND TARGET llama)
    get_target_property(_llama_target_sources llama SOURCES)
    set(_llama_patched_sources "")
    foreach(_llama_source IN LISTS _llama_target_sources)
        get_filename_component(_llama_source_absolute "${_llama_source}" ABSOLUTE
                               BASE_DIR "${llama_cpp_SOURCE_DIR}")
        if("${_llama_source_absolute}" STREQUAL "${_llama_legacy_model_source}")
            list(APPEND _llama_patched_sources "${_llama_renamed_model_source}")
        else()
            list(APPEND _llama_patched_sources "${_llama_source}")
        endif()
    endforeach()
    set_property(TARGET llama PROPERTY SOURCES "${_llama_patched_sources}")
endif()

# ============================================================
# LLAMA.CPP COMPATIBILITY PATCHES
# ============================================================

foreach(_llama_model_file IN ITEMS
    "${llama_cpp_SOURCE_DIR}/src/models/moshi.cpp"
    "${llama_cpp_SOURCE_DIR}/src/models/kimi-k31.cpp"
    "${llama_cpp_SOURCE_DIR}/src/models/qwen4exp.cpp"
)

    if(EXISTS "${_llama_model_file}")

        file(READ
            "${_llama_model_file}"
            _llama_model_source
        )

        string(
            FIND
            "${_llama_model_source}"
            "#include \"llama-kv-cache.h\""
            _llama_has_kv_header
        )

        if(_llama_has_kv_header EQUAL -1)

            string(
                REPLACE
                "#include \"models.h\""
                "#include \"models.h\"\n#include \"llama-kv-cache.h\""
                _llama_model_source
                "${_llama_model_source}"
            )

            file(
                WRITE
                "${_llama_model_file}"
                "${_llama_model_source}"
            )

        endif()

    endif()

endforeach()

# ============================================================
# APPLICATION
# ============================================================

add_executable(SkvizyGPT WIN32
    src/main.cpp
    src/util/IconFactory.cpp
    src/code/CodeHighlighter.cpp
    src/markdown/MarkdownRenderer.cpp
    src/util/ImageEditor.cpp
    src/chat/message/WrappingTextBrowser.cpp
    src/chat/message/CodeBlockWidget.cpp
    src/chat/message/UserMessageWidget.cpp
    src/chat/message/AssistantMessageWidget.cpp
    src/chat/composer/Composer.cpp
    src/chat/composer/AttachmentChip.cpp
    src/chat/composer/AttachPopupItem.cpp
    src/widgets/RoundedPopupFrame.cpp
    src/widgets/AppContextMenuFilter.cpp
    src/chat/ChatPage.cpp
    src/app/MainWindow.cpp
    src/dialogs/AISetupDialog.cpp
    src/engine/ModelLibrary.cpp
    src/engine/NativeModelManager.cpp
    src/engine/NativeInferenceWorker.cpp
    src/agent/AgentWorkspace.cpp
    src/storage/ChatDatabase.cpp
    src/util/GgufMetadata.cpp
    src/settings/SettingsDialog.cpp
)

target_include_directories(SkvizyGPT PRIVATE
    src
)

target_link_libraries(SkvizyGPT PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
    llama

)

# ============================================================
# GPU CONFIGURATION
# ============================================================

target_compile_definitions(SkvizyGPT PRIVATE

    SKVIZY_VERSION=\"${PROJECT_VERSION}\"

    SKVIZY_DEFAULT_GPU_LAYERS=${SKVIZY_DEFAULT_GPU_LAYERS}

    SKVIZY_DEFAULT_CPU_THREADS=${SKVIZY_DEFAULT_CPU_THREADS}

)

# Vulkan runtime
if(TARGET Vulkan::Vulkan)

    target_link_libraries(SkvizyGPT PRIVATE Vulkan::Vulkan)

endif()

# ============================================================
# WINDOWS
# ============================================================

if(WIN32)

    target_link_libraries(SkvizyGPT PRIVATE dwmapi psapi dxgi)

endif()

# ============================================================
# ASSETS
# ============================================================

if(EXISTS "${CMAKE_SOURCE_DIR}/src/assets")

    add_custom_command(
        TARGET SkvizyGPT
        POST_BUILD

        COMMAND ${CMAKE_COMMAND} -E copy_directory

            "${CMAKE_SOURCE_DIR}/src/assets"

            "$<TARGET_FILE_DIR:SkvizyGPT>/assets"

        COMMENT "Copying SkvizyGPT assets..."

    )

endif()

# ============================================================
# LLAMA.CPP RUNTIME DLLS
# ============================================================

add_custom_command(
    TARGET SkvizyGPT
    POST_BUILD

    COMMAND ${CMAKE_COMMAND} -E copy_directory

        "$<TARGET_FILE_DIR:llama>"

        "$<TARGET_FILE_DIR:SkvizyGPT>"

    COMMENT "Copying llama.cpp and GPU runtime DLLs..."

)

# Qt SQL SQLite driver. Locate it from the Qt6 package and copy it into
# <exe>/sqldriders/ for both single-config and multi-config builds.
if(TARGET Qt6::Core)
    get_target_property(_qt6_qt_libdir Qt6::Core LOCATION)
    get_filename_component(_qt6_qt_libdir "${_qt6_qt_libdir}" DIRECTORY)
    get_filename_component(_qt6_prefix "${_qt6_qt_libdir}" DIRECTORY)

    add_custom_command(
        TARGET SkvizyGPT
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:SkvizyGPT>/sqldrivers"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${_qt6_prefix}/plugins/sqldrivers/qsqlite$<$<CONFIG:Debug>:d>.dll"
            "$<TARGET_FILE_DIR:SkvizyGPT>/sqldrivers/qsqlite$<$<CONFIG:Debug>:d>.dll"
        COMMENT "Copying Qt SQLite SQL driver"
    )
endif()

# ============================================================
# COMPILER SETTINGS
# ============================================================

if(MSVC)

    target_compile_options(SkvizyGPT PRIVATE

        /utf-8

        /EHsc

    )

endif()

message(STATUS "========================================")
message(STATUS " SkvizyGPT configuration")
message(STATUS "========================================")
message(STATUS "Vulkan backend: ON")
message(STATUS "GPU layers: ${SKVIZY_DEFAULT_GPU_LAYERS}")
message(STATUS "CPU threads: ${SKVIZY_DEFAULT_CPU_THREADS}")
message(STATUS "========================================")
