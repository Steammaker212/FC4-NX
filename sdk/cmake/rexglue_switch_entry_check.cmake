# fc4-nx (2026-11-12, hw26): run after the Switch link (rexglue_switch.cmake), before packaging.
# crt0 enters the exception handler with "b __libnx_exception_entry" while the interrupted code's x9-x29 are live. If
# that branch needs a linker veneer (code over 128 MB from _start), the veneer overwrites x16 on every exception and
# emulated-access resume (hw26 crashed two seconds in). And the entry must not come before _start: an NRO starts at
# offset 0. Fails the build in either case.
#   cmake -DNM=<nm> -DELF=<elf> -P rexglue_switch_entry_check.cmake
execute_process(COMMAND "${NM}" "${ELF}" OUTPUT_VARIABLE _syms RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "entry check: ${NM} failed on ${ELF}")
endif()
if(_syms MATCHES "__libnx_exception_entry_veneer")
    message(FATAL_ERROR "entry check: crt0 reaches __libnx_exception_entry through a veneer (x16 lost on every "
                        "exception): the entry must stay within 128 MB of _start (exception_handler_switch.cpp)")
endif()
string(REGEX MATCH "([0-9a-fA-F]+) [Tt] __libnx_exception_entry\n" _m "${_syms}")
set(_entry "${CMAKE_MATCH_1}")
string(REGEX MATCH "([0-9a-fA-F]+) [Tt] _start\n" _m "${_syms}")
set(_start "${CMAKE_MATCH_1}")
if(NOT _entry OR NOT _start)
    message(FATAL_ERROR "entry check: __libnx_exception_entry or _start not found in ${ELF}")
endif()
math(EXPR _e "0x${_entry}")
math(EXPR _s "0x${_start}")
if(_e LESS _s)
    message(FATAL_ERROR "entry check: __libnx_exception_entry (0x${_entry}) comes before _start (0x${_start}): "
                        "the NRO would start in it")
endif()
math(EXPR _d "${_e} - ${_s}")
message(STATUS "entry check: __libnx_exception_entry ${_d} bytes after _start, no veneer")
