cmake_minimum_required(VERSION 3.22)
project(raylib_tests C)

if (NOT DEFINED DEVKITPRO)
    if (DEFINED ENV{DEVKITPRO})
        set(DEVKITPRO "$ENV{DEVKITPRO}")
    else ()
        set(DEVKITPRO "/opt/devkitpro")
    endif ()
endif ()

set(IS_OGC_PLATFORM FALSE)
if ("${PLATFORM}" STREQUAL "Wii")
    set(IS_OGC_PLATFORM TRUE)
    set(OGC_TAG "wii")
    set(OGC_LIB_DIR "wii")
    set(OGC_MACHINE_FLAG "-mrvl")
elseif ("${PLATFORM}" STREQUAL "GameCube")
    set(IS_OGC_PLATFORM TRUE)
    set(OGC_TAG "gc")
    set(OGC_LIB_DIR "cube")
    set(OGC_MACHINE_FLAG "-mogc")
endif ()

if (IS_OGC_PLATFORM)
    find_program(ELF2DOL_EXECUTABLE
        NAMES elf2dol
        HINTS "${DEVKITPRO}/tools/bin" "/opt/devkitpro/tools/bin"
        REQUIRED
    )
    set(OGC_DOL_OUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bin/${OGC_TAG}")
endif ()

function(raylib_add_test test_src)
    get_filename_component(test_name "${test_src}" NAME_WE)

    add_executable(${test_name} "${test_src}")
    target_compile_options(${test_name} PRIVATE -Wall -Wextra)

    if (IS_OGC_PLATFORM)
        target_compile_options(${test_name} PRIVATE ${OGC_MACHINE_FLAG})
        target_include_directories(${test_name} PRIVATE "${DEVKITPRO}/libogc/include")
        target_link_directories(${test_name} PRIVATE "${DEVKITPRO}/libogc/lib/${OGC_LIB_DIR}")
        target_link_options(${test_name} PRIVATE ${OGC_MACHINE_FLAG} -Wl,--gc-sections)
        target_link_libraries(${test_name} PRIVATE raylib ogc m)

        if ("${PLATFORM}" STREQUAL "Wii")
            target_link_libraries(${test_name} PRIVATE wiiuse bte)
        endif ()

        set(local_dol "${CMAKE_CURRENT_BINARY_DIR}/${test_name}.dol")
        set(dist_dol  "${OGC_DOL_OUT_DIR}/${test_name}_${OGC_TAG}.dol")

        add_custom_command(TARGET ${test_name} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${OGC_DOL_OUT_DIR}"
            COMMAND "${ELF2DOL_EXECUTABLE}" "$<TARGET_FILE:${test_name}>" "${local_dol}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${local_dol}" "${dist_dol}"
            COMMENT "Generating ${test_name}_${OGC_TAG}.dol"
            VERBATIM
        )
    else ()
        target_link_libraries(${test_name} PRIVATE raylib m)
    endif ()
endfunction()

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.c")
list(SORT TEST_SOURCES)

foreach(test_src IN LISTS TEST_SOURCES)
    raylib_add_test("${test_src}")
endforeach()