# Work around MSB8027 in the pinned llama.cpp revision.
if(NOT DEFINED LLAMA_SOURCE_DIR OR NOT IS_DIRECTORY "${LLAMA_SOURCE_DIR}")
    message(FATAL_ERROR "LLAMA_SOURCE_DIR is not a valid llama.cpp source directory")
endif()

set(_source "${LLAMA_SOURCE_DIR}/src/models/llama.cpp")
set(_renamed "${LLAMA_SOURCE_DIR}/src/models/llama-model-registry.cpp")

if(EXISTS "${_source}" AND NOT EXISTS "${_renamed}")
    file(RENAME "${_source}" "${_renamed}")
    message(STATUS "llama.cpp: renamed models/llama.cpp -> models/llama-model-registry.cpp")
elseif(EXISTS "${_source}" AND EXISTS "${_renamed}")
    # FIX: оба файла существуют — будет дублирование символов.
    # Это может случиться, если кто-то вручную скопировал файл.
    message(FATAL_ERROR
        "llama.cpp: both src/models/llama.cpp and src/models/llama-model-registry.cpp "
        "exist. Remove one of them to avoid duplicate symbols.")
elseif(NOT EXISTS "${_renamed}")
    message(STATUS "llama.cpp duplicate-basename source not present; no rename required")
endif()
