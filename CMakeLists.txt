cmake_minimum_required(VERSION 4.2)
project(hdr-cmd)

set(CMAKE_CXX_STANDARD 17)
add_compile_definitions(UNICODE _UNICODE)

include_directories(.)

add_executable(hdr-cmd
        hdr-cmd.h
        main.cpp)


if(MSVC)
    # /MT or /MTd
    set_target_properties(hdr-cmd PROPERTIES
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()


add_custom_command(TARGET hdr-cmd POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:hdr-cmd> $<TARGET_FILE_DIR:hdr-cmd>/hdr-on.exe
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:hdr-cmd> $<TARGET_FILE_DIR:hdr-cmd>/hdr-off.exe
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:hdr-cmd> $<TARGET_FILE_DIR:hdr-cmd>/hdr-toggle.exe
        COMMENT "hdr-on.exe hdr-off.exe hdr-toggle.exe"
)
