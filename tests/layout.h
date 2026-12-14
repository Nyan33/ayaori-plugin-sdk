/* SPDX-License-Identifier: GPL-3.0-only */
#include "ayplug_v2.h"
#include "ayeditor.h"
#include <stddef.h>
#include <float.h>
#ifdef __cplusplus
# include <type_traits>
# define CHECK(X) static_assert((X),#X)
CHECK(std::is_standard_layout_v<AyPluginV2>);
CHECK(std::is_trivially_copyable_v<AyBlockV2>);
CHECK((std::is_same_v<decltype(&ayaori_plugin_v2),AyEntryV2>));
#else
# define CHECK(X) _Static_assert((X),#X)
CHECK(_Generic(&ayaori_plugin_v2,AyEntryV2:1,default:0));
#endif
CHECK(sizeof(void*)==8 && sizeof(float)==4 && FLT_MANT_DIG==24 && FLT_MAX_EXP==128);
CHECK(sizeof(AyApi)==144 && offsetof(AyApi,render)==88 && AY_ABI_VERSION==1);
CHECK(sizeof(AyEvent)==32 && offsetof(AyEvent,value)==20);
CHECK(sizeof(AyParam)==48 && offsetof(AyParam,name)==24);
CHECK(sizeof(AyMediaV2)==56 && offsetof(AyMediaV2,sha256)==24);
CHECK(sizeof(AyBlockV2)==48 && offsetof(AyBlockV2,position)==8);
CHECK(offsetof(AyBlockV2,input)==16 && offsetof(AyBlockV2,events)==32);
CHECK(offsetof(AyBlockV2,count)==40 && offsetof(AyBlockV2,reserved)==44);
CHECK(sizeof(AyPluginV2)==144 && offsetof(AyPluginV2,id)==32);
CHECK(offsetof(AyPluginV2,parameters)==64 && offsetof(AyPluginV2,create)==72);
CHECK(offsetof(AyPluginV2,process)==96 && offsetof(AyPluginV2,bind)==136);
CHECK(AY_MAX_STATE==131072 && AY_MAX_MEDIA_V2==402653184);
CHECK(AY_EDITOR_ABI_V1==1 && AY_METER_MAX_V1==256);
CHECK(AY_EDIT_BEGIN==1 && AY_EDIT_SET==2 && AY_EDIT_END==3 && AY_EDIT_CANCEL==4);
CHECK(sizeof(AyKeysV1)==16 && offsetof(AyKeysV1,first)==8);
CHECK(sizeof(AyTelemetryV1)==32 && offsetof(AyTelemetryV1,capture)==24);
CHECK(sizeof(AyEditorHostV1)==64 && offsetof(AyEditorHostV1,read)==16);
CHECK(offsetof(AyEditorHostV1,asset)==48 && offsetof(AyEditorHostV1,reserved)==60);
CHECK(sizeof(AyEditorV1)==64 && offsetof(AyEditorV1,create)==24 && offsetof(AyEditorV1,destroy)==56);
#undef CHECK
