#include "Background.h"
#if defined (_WIN32)
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
#endif

namespace knokk
{
#if defined (_WIN32)
void* pinModule()
{
    HMODULE h = nullptr;
    GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR> (&pinModule), &h);
    return h;
}
void unpinAndExit (void* h) { if (h != nullptr) FreeLibraryAndExitThread (static_cast<HMODULE> (h), 0); }
#else
void* pinModule() { return nullptr; }
void unpinAndExit (void*) {}
#endif
} // namespace knokk
