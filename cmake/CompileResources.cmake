cmake_minimum_required(VERSION 3.20)

# 脚本在资源根目录运行。压缩数据只在构建期间存在，程序运行时直接读取只读字节数组。
file(READ "${OUTPUT_DIR}/files.txt" entries)
set(archive "${OUTPUT_DIR}/ui.zip")
file(ARCHIVE_CREATE OUTPUT "${archive}" PATHS ${entries} FORMAT zip)
file(SHA256 "${archive}" digest)
file(READ "${archive}" data HEX)
file(REMOVE "${archive}")

# 每行放 16 个字节，避免 MSVC 的单行长度限制。
string(REPEAT "[0-9a-f]" 32 line)
foreach(key IN ITEMS data digest)
    string(REGEX REPLACE "(${line})" "\\1\n" lines "${${key}}")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," ${key} "${lines}")
endforeach()
configure_file("${CMAKE_CURRENT_LIST_DIR}/NimEmbeddedResources.h.in"
    "${OUTPUT_DIR}/NimEmbeddedResources.h" @ONLY NEWLINE_STYLE CRLF)
