/* SPDX-License-Identifier: GPL-3.0-only */
#include "ayplug_v2.h"
#include "ay_editor_media_v1.h"
#include "ay_editor_state_v1.h"
#include "aycheck_editor_bank_v1.h"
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
CHECK(AY_EDITOR_MEDIA_ABI_V1==1 && AY_EDITOR_MEDIA_PAGE_V1==128 && AY_EDITOR_MEDIA_LIMIT_V1==65535);
CHECK(AY_MEDIA_EMPTY==0 && AY_MEDIA_READY==1 && AY_MEDIA_MISSING==2);
CHECK(sizeof(AyMediaHeaderV1)==152 && offsetof(AyMediaHeaderV1,instance)==0);
CHECK(offsetof(AyMediaHeaderV1,revision)==8 && offsetof(AyMediaHeaderV1,status)==16);
CHECK(offsetof(AyMediaHeaderV1,count)==20 && offsetof(AyMediaHeaderV1,label)==24);
CHECK(sizeof(AyMediaRowV1)==104 && offsetof(AyMediaRowV1,bank)==0);
CHECK(offsetof(AyMediaRowV1,program)==4 && offsetof(AyMediaRowV1,name)==8);
CHECK(sizeof(AyEditorMediaV1)==48 && offsetof(AyEditorMediaV1,abi)==0);
CHECK(offsetof(AyEditorMediaV1,size)==4 && offsetof(AyEditorMediaV1,context)==8);
CHECK(offsetof(AyEditorMediaV1,header)==16 && offsetof(AyEditorMediaV1,rows)==24);
CHECK(offsetof(AyEditorMediaV1,choose)==32 && offsetof(AyEditorMediaV1,audition)==40);
CHECK(AY_EDITOR_STATE_ABI_V1==1);
CHECK(sizeof(AyStateStampV1)==16 && offsetof(AyStateStampV1,revision)==8);
CHECK(sizeof(AyEditorStateV1)==32 && offsetof(AyEditorStateV1,abi)==0);
CHECK(offsetof(AyEditorStateV1,size)==4 && offsetof(AyEditorStateV1,context)==8);
CHECK(offsetof(AyEditorStateV1,read)==16 && offsetof(AyEditorStateV1,apply)==24);
CHECK(AY_EDITOR_BANK_ABI_V1==1 && AY_BANK_EMPTY==0 && AY_BANK_READY==1 && AY_BANK_MISSING==2);
CHECK(sizeof(AyBankHeaderV1)==64 && offsetof(AyBankHeaderV1,revision)==8);
CHECK(offsetof(AyBankHeaderV1,status)==16 && offsetof(AyBankHeaderV1,reserved)==20);
CHECK(offsetof(AyBankHeaderV1,bytes)==24 && offsetof(AyBankHeaderV1,sha256)==32);
CHECK(sizeof(AyEditorBankV1)==48 && offsetof(AyEditorBankV1,context)==8);
CHECK(offsetof(AyEditorBankV1,header)==16 && offsetof(AyEditorBankV1,read)==24);
CHECK(offsetof(AyEditorBankV1,choose)==32 && offsetof(AyEditorBankV1,apply)==40);
#undef CHECK
