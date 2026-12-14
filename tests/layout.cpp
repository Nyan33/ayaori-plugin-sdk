// SPDX-License-Identifier: GPL-3.0-only
#include "layout.h"
#include <cstring>
int main() {
    AyEntry entry1=ayaori_plugin;
    const auto* v1=entry1(1);
    if(!v1 || entry1(0) || entry1(2) || entry1(3) || v1->size!=sizeof(AyApi) ||
       std::strcmp(v1->name,"C legacy fixture"))return 1;
    AyEntryV2 entry=ayaori_plugin_v2;
    const auto* api=entry(2);
    return !api || entry(0) || entry(1) || entry(3) || api->size!=sizeof(AyPluginV2) ||
           std::strcmp(api->name,"C fixture");
}
