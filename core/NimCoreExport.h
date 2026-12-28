#pragma once

#if defined(_WIN32)
#  if defined(NimCore_EXPORTS)
#    define NIM_CORE_API __declspec(dllexport)
#  else
#    define NIM_CORE_API __declspec(dllimport)
#  endif
#else
#  define NIM_CORE_API __attribute__((visibility("default")))
#endif
