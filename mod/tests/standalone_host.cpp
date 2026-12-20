// Offline SDK fixture only. Never package or install.
#include "modloader.h"
static MLApi* table;
extern "C" __declspec(dllexport) void SetTestApi(MLApi* value) { table = value; }
extern "C" __declspec(dllexport) const MLApi* ModLoaderApi(int version) {
    return table && version <= table->version ? table : nullptr;
}
