# Installs the targets of a project and makes a CMake package out of them:
#
# - the binaries go to the default destinations from `GNUInstallDirs` (`bin` and `lib`),
#   and the `PUBLIC_HEADER` files of the targets go to `include/<includes name>/`;
# - `<package>Config.cmake`, `<package>Targets.cmake` and (if the project has a version)
#   `<package>ConfigVersion.cmake` go to `share/<package name in lower case>/`.
#
# The module is to be included at the end of the project's `CMakeLists.txt`, after its targets
# are defined. The `Config.cmake.in` template is taken from the folder of this module,
# wherever the module is included from, so the two files are always copied together,
# and one copy of them serves every project in a source tree. A project that needs a template
# of its own gets that one copied beside the module instead of the common one.
# `@PROJECT_NAME@` in a template stands for the package name.
#
# The targets have to declare the installed include folder themselves, the module doesn't
# add it to them:
#
#     include(GNUInstallDirs) # before using its variables, as otherwise they are empty
#
#     target_include_directories(${PROJECT_NAME}
#         PUBLIC
#             $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
#             $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
#     )
#
# Optional variables, to be set before including the module. The module doesn't reset them,
# so a `CMakeLists.txt` that includes it for more than one project sets them for each one:
#
# - `PROJECT_NAME_FOR_PACKAGE` - the name of the package, for when that is not the project name.
#   It takes the place of `PROJECT_NAME` in everything that the module does, including
#   the defaults of the variables below;
# - `PROJECT_TARGETS_TO_INSTALL` - the targets to install and export, by default that is
#   the one target named like the package;
# - `PROJECT_NAMESPACE_FOR_PACKAGE` - the namespace of the exported targets (without `::`),
#   by default they have none;
# - `PROJECT_INCLUDES_NAME_FOR_PACKAGE` - the folder inside `include/` for the `PUBLIC_HEADER`
#   files, by default that is the package name;
# - `PROJECT_DEPENDENCIES_FOR_PACKAGE` - the packages that the installed config has to find
#   before it loads the targets: one list item per `find_dependency()` call, holding
#   the arguments of that call, such as "zlib CONFIG REQUIRED". A template gets these calls
#   as `@PACKAGE_PROJECT_DEPENDENCIES@`, which the common `Config.cmake.in` has.
#
# Requires CMake 3.25 or newer (for `block()`).

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(PACKAGE_PROJECT_NAME "${PROJECT_NAME}")
if(NOT "${PROJECT_NAME_FOR_PACKAGE}" STREQUAL "")
    set(PACKAGE_PROJECT_NAME "${PROJECT_NAME_FOR_PACKAGE}")
endif()

# the default is not written back into `PROJECT_TARGETS_TO_INSTALL` - that variable belongs
# to the including scope, where the next project that includes this module (in the same
# `CMakeLists.txt` or in a subdirectory added after this point) would then find the target
# of this project instead of an empty list
set(PACKAGE_PROJECT_TARGETS "${PROJECT_TARGETS_TO_INSTALL}")
if("${PACKAGE_PROJECT_TARGETS}" STREQUAL "")
    set(PACKAGE_PROJECT_TARGETS "${PACKAGE_PROJECT_NAME}")
endif()

set(PACKAGE_PROJECT_INCLUDES_NAME "${PACKAGE_PROJECT_NAME}")
if(NOT "${PROJECT_INCLUDES_NAME_FOR_PACKAGE}" STREQUAL "")
    set(PACKAGE_PROJECT_INCLUDES_NAME "${PROJECT_INCLUDES_NAME_FOR_PACKAGE}")
endif()

set(PACKAGE_PROJECT_NAMESPACE "")
if(NOT "${PROJECT_NAMESPACE_FOR_PACKAGE}" STREQUAL "")
    set(PACKAGE_PROJECT_NAMESPACE "${PROJECT_NAMESPACE_FOR_PACKAGE}::")
endif()

# CMake looks for a package in the folders whose names start with the package name, ignoring
# the case, while the names of the config files have to match exactly. So the files keep
# the case of the package name, and the folder is always in lower case - that is one and the same
# folder on every file system, and for a package named like its vcpkg port (apart from the case)
# it is also the folder where vcpkg puts its own files
string(TOLOWER "${PACKAGE_PROJECT_NAME}" PACKAGE_PROJECT_FOLDER)
set(PACKAGE_PROJECT_CONFIG_DESTINATION "share/${PACKAGE_PROJECT_FOLDER}")

# install the target(s) and create export-set
install(TARGETS ${PACKAGE_PROJECT_TARGETS}
    EXPORT "${PACKAGE_PROJECT_NAME}Targets"
    PUBLIC_HEADER DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/${PACKAGE_PROJECT_INCLUDES_NAME}" # include/SomeLibrary
)

# generate and install export file
install(EXPORT "${PACKAGE_PROJECT_NAME}Targets"
    FILE "${PACKAGE_PROJECT_NAME}Targets.cmake"
    NAMESPACE "${PACKAGE_PROJECT_NAMESPACE}"
    DESTINATION "${PACKAGE_PROJECT_CONFIG_DESTINATION}"
)

# the `find_dependency()` calls for the config file
set(PACKAGE_PROJECT_DEPENDENCIES "")
if(NOT "${PROJECT_DEPENDENCIES_FOR_PACKAGE}" STREQUAL "")
    string(APPEND PACKAGE_PROJECT_DEPENDENCIES "include(CMakeFindDependencyMacro)\n")
    foreach(PACKAGE_PROJECT_DEPENDENCY IN LISTS PROJECT_DEPENDENCIES_FOR_PACKAGE)
        string(APPEND PACKAGE_PROJECT_DEPENDENCIES "find_dependency(${PACKAGE_PROJECT_DEPENDENCY})\n")
    endforeach()
endif()

# create config file
block()
    # templates refer to the package as `@PROJECT_NAME@`, so that is what the project name is
    # while a template is configured, and only inside this block
    set(PROJECT_NAME "${PACKAGE_PROJECT_NAME}")
    configure_package_config_file(
        "${CMAKE_CURRENT_LIST_DIR}/Config.cmake.in" # beside this module, not beside the project
        "${CMAKE_CURRENT_BINARY_DIR}/${PACKAGE_PROJECT_NAME}Config.cmake"
        INSTALL_DESTINATION "${PACKAGE_PROJECT_CONFIG_DESTINATION}"
    )
endblock()
set(PACKAGE_PROJECT_CONFIG_FILES "${CMAKE_CURRENT_BINARY_DIR}/${PACKAGE_PROJECT_NAME}Config.cmake")

# generate the version file for the config file, which is only possible for a project with a version.
# It is quoted, because without `VERSION` in `project()` the variable is not defined, and an unquoted
# reference to it (or to one that is set to an empty string) would vanish from the condition
if(NOT "${PROJECT_VERSION}" STREQUAL "")
    # the version file of a package with binaries refuses a project that has a different pointer size,
    # which makes no sense for a package of nothing but `INTERFACE` (header-only) libraries
    set(PACKAGE_PROJECT_ARCH_INDEPENDENT "ARCH_INDEPENDENT")
    foreach(PACKAGE_PROJECT_TARGET IN LISTS PACKAGE_PROJECT_TARGETS)
        get_target_property(PACKAGE_PROJECT_TARGET_TYPE ${PACKAGE_PROJECT_TARGET} TYPE)
        if(NOT PACKAGE_PROJECT_TARGET_TYPE STREQUAL "INTERFACE_LIBRARY")
            set(PACKAGE_PROJECT_ARCH_INDEPENDENT "")
        endif()
    endforeach()

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/${PACKAGE_PROJECT_NAME}ConfigVersion.cmake"
        COMPATIBILITY AnyNewerVersion
        ${PACKAGE_PROJECT_ARCH_INDEPENDENT}
    )
    list(APPEND PACKAGE_PROJECT_CONFIG_FILES "${CMAKE_CURRENT_BINARY_DIR}/${PACKAGE_PROJECT_NAME}ConfigVersion.cmake")
endif()

# install config files
install(FILES ${PACKAGE_PROJECT_CONFIG_FILES}
    DESTINATION "${PACKAGE_PROJECT_CONFIG_DESTINATION}"
)
