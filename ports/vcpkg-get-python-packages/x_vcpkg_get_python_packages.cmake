include_guard(GLOBAL)

# (an addition of this registry, which upstream's module does not have, see _notes.md of this port)
# pip keeps the wheels that it downloads in its own HTTP cache, but it still asks the package index
# for the list of versions on every run, and it has no mode that would install from that cache
# without the index, so offline the installation fails even with all the wheels cached. Instead,
# the packages are installed without the index from a folder of wheels in the vcpkg downloads folder,
# and only when that is not enough, the wheels are taken from the index and added to the folder.
# The folder is never refreshed by itself: a package stays at the version that is already there
# until its wheel is deleted
function(z_vcpkg_get_python_packages_install)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "PYTHON;LOGNAME" "ARGUMENTS")

    set(WHEELS_DIR "${DOWNLOADS}/python-wheels")
    file(MAKE_DIRECTORY "${WHEELS_DIR}")

    # a failure here is expected when some of the wheels are not in the folder yet
    execute_process(
        COMMAND "${arg_PYTHON}" -I -m pip install --no-index --find-links "${WHEELS_DIR}" ${arg_ARGUMENTS}
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        OUTPUT_FILE "${CURRENT_BUILDTREES_DIR}/${arg_LOGNAME}-local-out.log"
        ERROR_FILE "${CURRENT_BUILDTREES_DIR}/${arg_LOGNAME}-local-err.log"
        RESULT_VARIABLE PIP_RESULT
    )
    if(PIP_RESULT EQUAL 0)
        message(STATUS "Installed from the local wheels in ${WHEELS_DIR}")
        return()
    endif()

    message(STATUS "Not everything is in ${WHEELS_DIR}, getting the wheels from the package index")
    # `pip wheel` takes the dependencies too, and it builds a wheel when only a source package fits,
    # so the installation from the folder never needs a build backend
    set(NEW_WHEELS_DIR "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-wheels")
    file(REMOVE_RECURSE "${NEW_WHEELS_DIR}")
    vcpkg_execute_required_process(
        COMMAND "${arg_PYTHON}" -I -m pip wheel --wheel-dir "${NEW_WHEELS_DIR}" ${arg_ARGUMENTS}
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "${arg_LOGNAME}-download"
    )
    file(GLOB NEW_WHEELS "${NEW_WHEELS_DIR}/*.whl")
    foreach(NEW_WHEEL IN LISTS NEW_WHEELS)
        get_filename_component(WHEEL_NAME "${NEW_WHEEL}" NAME)
        if(EXISTS "${WHEELS_DIR}/${WHEEL_NAME}")
            continue()
        endif()
        # copied under a temporary name and then renamed, so that another build with the same downloads
        # folder never sees an incomplete wheel (pip ignores files that do not end with `.whl`), and
        # when that build has put the same wheel there first, its copy is kept
        string(RANDOM LENGTH 8 TEMPORARY_SUFFIX)
        set(TEMPORARY_WHEEL "${WHEELS_DIR}/${WHEEL_NAME}.${TEMPORARY_SUFFIX}.tmp")
        file(COPY_FILE "${NEW_WHEEL}" "${TEMPORARY_WHEEL}")
        file(RENAME "${TEMPORARY_WHEEL}" "${WHEELS_DIR}/${WHEEL_NAME}" NO_REPLACE RESULT RENAME_RESULT)
        if(RENAME_RESULT STREQUAL "NO_REPLACE")
            file(REMOVE "${TEMPORARY_WHEEL}")
        elseif(NOT RENAME_RESULT STREQUAL "0")
            file(REMOVE "${TEMPORARY_WHEEL}")
            message(FATAL_ERROR "Could not add ${WHEEL_NAME} to ${WHEELS_DIR}: ${RENAME_RESULT}")
        endif()
    endforeach()
    file(REMOVE_RECURSE "${NEW_WHEELS_DIR}")

    vcpkg_execute_required_process(
        COMMAND "${arg_PYTHON}" -I -m pip install --no-index --find-links "${WHEELS_DIR}" ${arg_ARGUMENTS}
        WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
        LOGNAME "${arg_LOGNAME}"
    )
endfunction()

function(x_vcpkg_get_python_packages)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "PYTHON_VERSION;PYTHON_EXECUTABLE;REQUIREMENTS_FILE;OUT_PYTHON_VAR" "PACKAGES")

    if(DEFINED arg_PYTHON_VERSION AND NOT DEFINED arg_PYTHON_EXECUTABLE)
        vcpkg_find_acquire_program(PYTHON${arg_PYTHON_VERSION})
        set(arg_PYTHON_EXECUTABLE "${PYTHON${arg_PYTHON_VERSION}}")
    endif()

    if(NOT DEFINED arg_PYTHON_EXECUTABLE AND NOT DEFINED arg_PYTHON_VERSION)
        message(FATAL_ERROR "PYTHON_EXECUTABLE or PYTHON_VERSION must be specified")
    elseif(NOT DEFINED arg_PYTHON_VERSION)
        if(arg_PYTHON_EXECUTABLE MATCHES "(python3|python-3)")
            set(arg_PYTHON_VERSION 3)
        else()
            set(arg_PYTHON_VERSION 2)
        endif()
    endif()

    if(NOT DEFINED arg_OUT_PYTHON_VAR)
        set(arg_OUT_PYTHON_VAR "PYTHON${arg_PYTHON_VERSION}")
    endif()

    if(NOT DEFINED arg_PACKAGES AND NOT DEFINED arg_REQUIREMENTS_FILE)
        message(FATAL_ERROR "PACKAGES or REQUIREMENTS_FILE must be specified")
    endif()
    if(DEFINED arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "${CMAKE_CURRENT_FUNCTION} was passed extra arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()

    get_filename_component(python_dir "${arg_PYTHON_EXECUTABLE}" DIRECTORY)
    set(ENV{PYTHONNOUSERSITE} "1")
    if(
        CMAKE_HOST_WIN32
        AND
        (
            "${python_dir}" MATCHES "(${DOWNLOADS}|${CURRENT_HOST_INSTALLED_DIR})"
            OR
            (
                VCPKG_TARGET_ARCHITECTURE STREQUAL "x86"
                AND
                ("${python_dir}" MATCHES "(${CURRENT_INSTALLED_DIR})")
            )
        )
    ) # inside vcpkg and Windows host or compatible target
        if(NOT EXISTS "${python_dir}/easy_install${VCPKG_HOST_EXECUTABLE_SUFFIX}")
            if(NOT EXISTS "${python_dir}/Scripts/pip${VCPKG_HOST_EXECUTABLE_SUFFIX}")
                if(arg_PYTHON_VERSION STREQUAL 3)
                    vcpkg_from_github(
                        OUT_SOURCE_PATH PYFILE_PATH
                        REPO pypa/get-pip
                        REF 26.2.2
                        SHA512 0e2ae12f15b34cf8c52069e62b0174b0579e8a3c573b6d99706b61708f51ecba80d6b93db56635206e01052d3786e8937c028d5bab64083b5e3aee54005883ac
                    )
                    vcpkg_execute_required_process(COMMAND "${arg_PYTHON_EXECUTABLE}" "${PYFILE_PATH}/public/get-pip.py" --no-warn-script-location
                                                   WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
                                                   LOGNAME "get-pip-${TARGET_TRIPLET}")
                elseif(arg_PYTHON_VERSION STREQUAL 2)
                    vcpkg_download_distfile(PYFILE
                        URLS "https://bootstrap.pypa.io/pip/2.7/get-pip.py"
                        FILENAME "get-pip.py"
                        SHA512 8c74bdaff57a2dcf2aa69c4c218b7d5f3bf4a470dbda2d7c8d1b53862c84e2a83cd04c3cd20cf80dc0e4076b113a734413e31d6a9853f41e894398e7f88f848e
                    )
                    vcpkg_execute_required_process(COMMAND "${arg_PYTHON_EXECUTABLE}" "${PYFILE}" --no-warn-script-location
                                                   WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
                                                   LOGNAME "get-pip-${TARGET_TRIPLET}")
                endif()
            endif()
            vcpkg_execute_required_process(COMMAND "${python_dir}/Scripts/pip${VCPKG_HOST_EXECUTABLE_SUFFIX}" install virtualenv --no-warn-script-location
                                           WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
                                           LOGNAME "pip-install-virtualenv-${TARGET_TRIPLET}")
        else()
            vcpkg_execute_required_process(COMMAND "${python_dir}/easy_install${VCPKG_HOST_EXECUTABLE_SUFFIX}" virtualenv --no-warn-script-location #${_package}
                                           WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
                                           LOGNAME "easy-install-virtualenv-${TARGET_TRIPLET}")
        endif()
    endif()
    set(venv_path "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-venv")
    file(REMOVE_RECURSE "${venv_path}") # remove old venv
    file(MAKE_DIRECTORY "${venv_path}")
    if(CMAKE_HOST_WIN32)
        file(MAKE_DIRECTORY "${python_dir}/DLLs")
        set(python_sub_path /Scripts)
        set(python_venv virtualenv)
        file(GLOB python_zipped_stdlib "${python_dir}/python3*.zip")
        if(python_zipped_stdlib)
            file(COPY ${python_zipped_stdlib} DESTINATION "${venv_path}/Scripts")
        endif()
        set(python_venv_options "--app-data" "${venv_path}/data")
    else()
        set(python_sub_path /bin)
        if(arg_PYTHON_VERSION STREQUAL 3)
            set(python_venv venv)
        elseif(arg_PYTHON_VERSION STREQUAL 2)
            set(python_venv virtualenv)
        endif()
        set(python_venv_options --symlinks)
    endif()

    set(ENV{PYTHONNOUSERSITE} "1")
    message(STATUS "Setting up Python virtual environment...")
    vcpkg_execute_required_process(COMMAND "${arg_PYTHON_EXECUTABLE}" -I -m "${python_venv}" ${python_venv_options} "${venv_path}"
                                   WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}"
                                   LOGNAME "venv-setup-${TARGET_TRIPLET}")
    vcpkg_add_to_path(PREPEND "${venv_path}${python_sub_path}")
    set(${arg_OUT_PYTHON_VAR} "${venv_path}${python_sub_path}/python${VCPKG_HOST_EXECUTABLE_SUFFIX}")
    set(ENV{VIRTUAL_ENV} "${venv_path}")
    unset(ENV{PYTHONHOME})
    unset(ENV{PYTHONPATH})
    if(DEFINED arg_REQUIREMENTS_FILE)
        message(STATUS "Installing requirements from: ${arg_REQUIREMENTS_FILE}")
        z_vcpkg_get_python_packages_install(
            PYTHON "${${arg_OUT_PYTHON_VAR}}"
            LOGNAME "pip-install-requirements-file-${TARGET_TRIPLET}"
            ARGUMENTS -r "${arg_REQUIREMENTS_FILE}"
        )
    endif()
    if(DEFINED arg_PACKAGES)
        message(STATUS "Installing Python packages: ${arg_PACKAGES}")
        z_vcpkg_get_python_packages_install(
            PYTHON "${${arg_OUT_PYTHON_VAR}}"
            LOGNAME "pip-install-packages-${TARGET_TRIPLET}"
            ARGUMENTS ${arg_PACKAGES}
        )
    endif()
    message(STATUS "Setting up Python virtual environment finished")
    set(${arg_OUT_PYTHON_VAR} "${${arg_OUT_PYTHON_VAR}}" PARENT_SCOPE)
    set(${arg_OUT_PYTHON_VAR} "${${arg_OUT_PYTHON_VAR}}" CACHE PATH "" FORCE)
endfunction()
