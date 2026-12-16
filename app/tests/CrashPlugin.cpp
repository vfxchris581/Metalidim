// A deliberately broken "VST3" used by the studio self-test: it crashes as soon as a host asks
// for its factory, like an unlicensed or broken plug-in can. The scanner must survive it.
#include <cstdlib>

#if defined(_WIN32)
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

EXPORT void* GetPluginFactory() {
    std::abort();
}
EXPORT bool InitDll() { return true; }
EXPORT bool ExitDll() { return true; }
EXPORT bool ModuleEntry(void*) { return true; }
EXPORT bool ModuleExit() { return true; }
