#include <windhawk_utils.h>

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shldisp.h>
#include <iphlpapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// WinRT headers, if any, follow after undefining the GetCurrentTime macro.
#ifdef GetCurrentTime
#undef GetCurrentTime
#endif

#define LOG(...) Wh_Log(__VA_ARGS__)

namespace {
