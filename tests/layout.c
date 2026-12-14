/* SPDX-License-Identifier: GPL-3.0-only */
#include "layout.h"
/* The host and the implementation are deliberately compiled in different languages. */
static const AyApi legacy={ .abi=AY_ABI_VERSION,.size=sizeof(AyApi),.name="C legacy fixture" };
const AyApi* ayaori_plugin(uint32_t abi){return abi==AY_ABI_VERSION ? &legacy : NULL;}
static const AyPluginV2 plugin={ .abi=AY_ABI_V2,.size=sizeof(AyPluginV2),.name="C fixture" };
const AyPluginV2* ayaori_plugin_v2(uint32_t abi){return abi==AY_ABI_V2 ? &plugin : NULL;}
