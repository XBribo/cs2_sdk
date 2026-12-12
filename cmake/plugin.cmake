# One standalone Metamod plugin per project. Resource names are relative to configs/addons/<target>.
function(cs2_sdk_add_plugin target)
    cmake_parse_arguments(PARSE_ARGV 1 plugin "" "" "SOURCES;INCLUDE_DIRS;RESOURCES")
    if(plugin_UNPARSED_ARGUMENTS OR NOT plugin_SOURCES OR NOT plugin_RESOURCES)
        message(FATAL_ERROR "Expected SOURCES, optional INCLUDE_DIRS and RESOURCES for ${target}")
    endif()

    add_library(${target} SHARED ${plugin_SOURCES})
    _cs2_sdk_configure_target(${target})
    target_link_libraries(${target} PRIVATE cs2_sdk)
    if(MSVC)
        target_link_options(${target} PRIVATE /NODEFAULTLIB:LIBCMTD)
    else()
        # Isolate static protobuf and logging symbols between Linux plugins.
        target_link_options(${target} PRIVATE "LINKER:-z,defs" "LINKER:--exclude-libs,ALL")
        set_target_properties(${target} PROPERTIES SKIP_BUILD_RPATH TRUE BUILD_RPATH "" INSTALL_RPATH "")
    endif()

    if(NOT DEFINED PLUGIN_VERSION)
        set(PLUGIN_VERSION "${PROJECT_VERSION}")
    endif()
    target_compile_definitions(${target} PRIVATE SEMVER="${PLUGIN_VERSION}")
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/generated" src src/core src/utils ${plugin_INCLUDE_DIRS})

    # Query Git at build time, but only rewrite the header when the revision changes.
    find_package(Git QUIET)
    set(header "${CMAKE_CURRENT_BINARY_DIR}/generated/plugin_build_info.h")
    add_custom_target(${target}_build_info
        COMMAND "${CMAKE_COMMAND}"
            "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
            "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DOUTPUT_FILE=${header}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/UpdateBuildInfo.cmake"
        BYPRODUCTS "${header}"
        VERBATIM
    )
    add_dependencies(${target} ${target}_build_info)
    _cs2_sdk_plugin_format(${target})
    _cs2_sdk_plugin_package(${target} ${plugin_RESOURCES})
endfunction()

function(_cs2_sdk_plugin_package target)
    if(WIN32)
        set(platform win64)
    else()
        set(platform linuxsteamrt64)
    endif()
    set(addons "${CMAKE_CURRENT_BINARY_DIR}/package/addons")
    set(bin "${addons}/${target}/bin/${platform}")
    # A generator expression prevents multi-config generators appending /Release.
    set_target_properties(${target} PROPERTIES
        PREFIX ""
        RUNTIME_OUTPUT_DIRECTORY "$<1:${bin}>"
        LIBRARY_OUTPUT_DIRECTORY "$<1:${bin}>"
    )

    set(vdf "${CMAKE_CURRENT_BINARY_DIR}/${target}.vdf")
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/plugin.vdf.in" "${vdf}" @ONLY)
    set(files ${ARGN})
    list(TRANSFORM files PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/configs/addons/${target}/")
    add_custom_target(${target}_resources
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${addons}/metamod" "${addons}/${target}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${vdf}" "${addons}/metamod/${target}.vdf"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${files} "${addons}/${target}"
        VERBATIM
    )
    add_dependencies(${target} ${target}_resources)
endfunction()

function(_cs2_sdk_plugin_format target)
    option(ENABLE_FORMAT_CHECK "Run clang-format check before building ${target}" OFF)
    find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format clang-format.exe)
    if(CLANG_FORMAT_EXECUTABLE)
        # Never format the SDK submodule or its dependencies.
        set(files "")
        foreach(ext c cc cpp cxx h hh hpp hxx inl)
            file(GLOB top CONFIGURE_DEPENDS LIST_DIRECTORIES false "src/*.${ext}" "src/core/*.${ext}")
            file(GLOB_RECURSE nested CONFIGURE_DEPENDS LIST_DIRECTORIES false
                "src/features/*.${ext}" "src/bridge/*.${ext}" "src/utils/*.${ext}" "src/core/entity/*.${ext}")
            list(APPEND files ${top} ${nested})
        endforeach()
        add_custom_target(format
            COMMAND "${CLANG_FORMAT_EXECUTABLE}" -i --style=file ${files} VERBATIM)
        add_custom_target(format-check
            COMMAND "${CLANG_FORMAT_EXECUTABLE}" --dry-run --Werror --style=file ${files} VERBATIM)
    else()
        foreach(name format format-check)
            add_custom_target(${name}
                COMMAND "${CMAKE_COMMAND}" -E echo "clang-format was not found. Set CLANG_FORMAT_EXECUTABLE."
                COMMAND "${CMAKE_COMMAND}" -E false VERBATIM)
        endforeach()
    endif()
    if(ENABLE_FORMAT_CHECK)
        add_dependencies(${target} format-check)
    endif()
endfunction()
