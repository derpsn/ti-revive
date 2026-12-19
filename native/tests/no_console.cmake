# no_console.cmake - cmake -DEXE=<file.exe> -P no_console.cmake: fails for a Windows console program. Windows opens a
# terminal window for one that no program starts, e.g. from the Run key at sign-in (#65, E678)
file(READ "${EXE}" lfanew OFFSET 60 LIMIT 4 HEX) # little endian: where the PE header starts
string(REGEX REPLACE "(..)(..)(..)(..)" "\\4\\3\\2\\1" lfanew "${lfanew}")
math(EXPR at "0x${lfanew} + 92") # signature 4, file header 20, optional header: Subsystem at 68
file(READ "${EXE}" subsystem OFFSET ${at} LIMIT 2 HEX)
if(NOT subsystem STREQUAL "0200") # 2 = Windows, 3 = console
    message(FATAL_ERROR "${EXE}: subsystem ${subsystem}, not 0200: Windows opens a terminal window for it at sign-in")
endif()
