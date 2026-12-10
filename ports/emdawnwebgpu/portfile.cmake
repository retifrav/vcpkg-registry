# the port version is the date of this release tag, see _notes.md
set(RELEASE_TAG "v20260423.175430")

# the package has to be the release that the Emscripten of this build pins for its own
# `--use-port=emdawnwebgpu` (see _notes.md), as another one might not work with that Emscripten.
# The pin changes only with an emsdk update, so this fails only when the emsdk gets ahead of the port
vcpkg_cmake_get_vars(CMAKE_VARS_FILE)
include("${CMAKE_VARS_FILE}")
file(REAL_PATH "${VCPKG_DETECTED_CMAKE_CXX_COMPILER}" EMSCRIPTEN_CXX_COMPILER)
cmake_path(GET EMSCRIPTEN_CXX_COMPILER PARENT_PATH EMSCRIPTEN_ROOT)
set(EMSCRIPTEN_VERSION "of unknown version")
if(EXISTS "${EMSCRIPTEN_ROOT}/emscripten-version.txt")
    file(STRINGS "${EMSCRIPTEN_ROOT}/emscripten-version.txt" EMSCRIPTEN_VERSION LIMIT_COUNT 1)
    string(REPLACE "\"" "" EMSCRIPTEN_VERSION "${EMSCRIPTEN_VERSION}")
endif()
# the release tag is `_VERSION` in the port file since Emscripten 4.0.16, and `TAG` in 4.0.10-4.0.15
set(EMSCRIPTEN_PORT_FILE "${EMSCRIPTEN_ROOT}/tools/ports/emdawnwebgpu.py")
set(EMSCRIPTEN_RELEASE_TAG "")
if(EXISTS "${EMSCRIPTEN_PORT_FILE}")
    file(STRINGS "${EMSCRIPTEN_PORT_FILE}" EMSCRIPTEN_TAG_LINES REGEX "^(_VERSION|TAG) = '[^']+'")
    if(EMSCRIPTEN_TAG_LINES)
        list(GET EMSCRIPTEN_TAG_LINES 0 EMSCRIPTEN_TAG_LINE)
        string(REGEX REPLACE "^[^']*'([^']+)'.*$" "\\1" EMSCRIPTEN_RELEASE_TAG "${EMSCRIPTEN_TAG_LINE}")
    endif()
endif()
if(EMSCRIPTEN_RELEASE_TAG STREQUAL "")
    message(FATAL_ERROR
        "Could not find which emdawnwebgpu release Emscripten ${EMSCRIPTEN_VERSION} (${EMSCRIPTEN_ROOT}) "
        "pins for its own `--use-port=emdawnwebgpu`: there is no `_VERSION` or `TAG` in ${EMSCRIPTEN_PORT_FILE}, "
        "so it cannot be checked against ${RELEASE_TAG} from this port"
    )
elseif(NOT EMSCRIPTEN_RELEASE_TAG STREQUAL RELEASE_TAG)
    message(FATAL_ERROR
        "This port has emdawnwebgpu ${RELEASE_TAG}, but Emscripten ${EMSCRIPTEN_VERSION} (${EMSCRIPTEN_ROOT}) "
        "pins ${EMSCRIPTEN_RELEASE_TAG} for its own `--use-port=emdawnwebgpu`. Use the version of this port "
        "with ${EMSCRIPTEN_RELEASE_TAG}, or an Emscripten that pins ${RELEASE_TAG}"
    )
endif()

# the package has generated headers and JavaScript files, which are not in Dawn's repository,
# so it is downloaded from the GitHub release (or from its copy on files.decovar.dev) instead of
# being fetched with vcpkg_from_git()
vcpkg_download_distfile(
    ARCHIVE
    URLS
        "https://github.com/google/dawn/releases/download/${RELEASE_TAG}/emdawnwebgpu_pkg-${RELEASE_TAG}.zip"
        "https://files.decovar.dev/public/packages/emdawnwebgpu/${RELEASE_TAG}/src/emdawnwebgpu_pkg-${RELEASE_TAG}.zip"
    FILENAME "emdawnwebgpu_pkg-${RELEASE_TAG}.zip"
    SHA512 42784f70b67197c614322f9fabb0f1dc64228a0de10e88f99941fa9d29bee9ad6683f4651d4eefd5a7a9fbd1f976eb522b190b683219ed1793e9b531c602ffa6
)

vcpkg_extract_source_archive(
    SOURCE_PATH
    ARCHIVE "${ARCHIVE}"
)

# nothing is built here, emcc compiles webgpu.cpp itself, into its own cache, when linking
# a program with the port file. The package goes into share/ as it is, because the port file
# finds the headers and the sources relative to itself and adds the include folders
# to the compiler options itself, so in include/ the headers would only reach targets
# that do not use the port, see _notes.md
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
file(INSTALL
    "${SOURCE_PATH}/"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
    PATTERN "LICENSE" EXCLUDE
)

file(INSTALL
    "${CMAKE_CURRENT_LIST_DIR}/emdawnwebgpuConfig.cmake"
    "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)

vcpkg_install_copyright(
    FILE_LIST
        "${SOURCE_PATH}/webgpu_cpp/LICENSE"
        "${SOURCE_PATH}/webgpu/src/LICENSE"
)
