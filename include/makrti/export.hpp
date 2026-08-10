#pragma once

#if defined(_WIN32) && !defined(MAKRTI_STATIC)
#  if defined(MAKRTI_BUILDING_LIBRARY)
#    define MAKRTI_API __declspec(dllexport)
#  else
#    define MAKRTI_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) && !defined(MAKRTI_STATIC)
#  define MAKRTI_API __attribute__((visibility("default")))
#else
#  define MAKRTI_API
#endif
