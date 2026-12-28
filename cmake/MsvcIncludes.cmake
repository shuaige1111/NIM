# 从 MSVC 自己输出的包含信息取前缀，兼容不同语言包和终端代码页。
set(probe_dir "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/MsvcIncludes")
file(MAKE_DIRECTORY "${probe_dir}")
file(WRITE "${probe_dir}/probe.h" "\n")
file(WRITE "${probe_dir}/probe.c" "#include \"probe.h\"\n")
execute_process(
    COMMAND "${CMAKE_C_COMPILER}" /nologo /showIncludes /c probe.c
    WORKING_DIRECTORY "${probe_dir}"
    ENCODING NONE
    OUTPUT_VARIABLE include_output
    RESULT_VARIABLE include_result)
if(include_result EQUAL 0 AND include_output MATCHES "(^|\n)([^:\n]*:[^:\n]*:[ \t]*)")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_2}")
endif()
