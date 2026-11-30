// Microsoft's compiler intrinsics and C library extras that the PC layer uses, for Linux. Force
// included into the game's own sources by CMakeLists.txt (Linux only); Windows builds never see it.
#pragma once

#if !defined(_WIN32)

#include <strings.h>

#include <cstdint>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <cwctype>

inline uint16_t _byteswap_ushort(uint16_t v) { return __builtin_bswap16(v); }
inline uint32_t _byteswap_ulong(uint32_t v) { return __builtin_bswap32(v); }
inline uint64_t _byteswap_uint64(uint64_t v) { return __builtin_bswap64(v); }

inline int localtime_s(std::tm* out, const std::time_t* t) { return localtime_r(t, out) ? 0 : 1; }
inline int gmtime_s(std::tm* out, const std::time_t* t) { return gmtime_r(t, out) ? 0 : 1; }
inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
inline int _strnicmp(const char* a, const char* b, size_t n) { return strncasecmp(a, b, n); }
inline int _wcsicmp(const wchar_t* a, const wchar_t* b) { return wcscasecmp(a, b); }
// A path's own string is char here (wchar_t on Windows): compared with a wide (ASCII) literal.
inline int _wcsicmp(const char* a, const wchar_t* b) {
  for (;; ++a, ++b) {
    const int ca = int(std::towlower(wint_t(static_cast<unsigned char>(*a))));
    const int cb = int(std::towlower(wint_t(*b)));
    if (ca != cb || ca == 0) return ca - cb;
  }
}

#endif  // !_WIN32
