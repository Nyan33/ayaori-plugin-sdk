/* SPDX-License-Identifier: GPL-3.0-only
 * One voice, two silent tone switches and a two-byte status snapshot.
 * An ordinary ABI 2 host does not need to know about the extra exports.
 */
#include "ayeditor.h"
#include "aystate_v2.h"
#include <stdlib.h>

#define TONE_ID "org.ayaori.tonelamp"
enum { Level=2001, Round=24, Bright=25, Tag=0x504d414c };
static const AyParam level={Level,0,AY_AUTOMATE,0,1,.65f,"Level","Output",NULL};
typedef struct Tone {
    double rate, phase, step;
    uint32_t note, lane;
    float level, velocity;
    uint8_t bright;
} Tone;

static void reset(void* data) {
    Tone* t=(Tone*)data;
    t->bright=0;
    t->note=0;
    t->phase=0;
}
static void* create(uint32_t rate) {
    Tone* t;
    if(rate<8000 || rate>192000)return NULL;
    t=(Tone*)calloc(1,sizeof(Tone));
    if(t){t->rate=rate;t->level=level.initial;}
    return t;
}
static int32_t get(const void* data,uint32_t param,float* out) {
    if(!data || param!=Level || !out)return AY_INVALID;
    *out=((const Tone*)data)->level;
    return AY_OK;
}
static int32_t set(void* data,uint32_t param,float value) {
    if(!data || param!=Level || !ay_value_v2(&level,value))return AY_INVALID;
    ((Tone*)data)->level=value;
    return AY_OK;
}
static uint32_t save(const void* data,uint8_t* out,uint32_t size) {
    return data?ay_save_params_v2(Tag,&level,1,&((const Tone*)data)->level,out,size):0;
}
static int32_t load(void* data,const uint8_t* bytes,uint32_t size) {
    if(!data || ay_load_params_v2(Tag,&level,1,&((Tone*)data)->level,bytes,size)!=AY_OK)return AY_INVALID;
    reset(data);
    return AY_OK;
}
static void apply(Tone* t,const AyEvent* e) {
    if(e->kind==AY_PANIC){reset(t);return;}
    if(e->kind==AY_PARAMETER){t->level=e->value;return;}
    if(e->kind==AY_OFF){
        if(t->note==e->id && t->lane==e->lane)t->note=0;
        return;
    }
    if(e->kind!=AY_ON)return;
    if(e->value==Round || e->value==Bright){
        t->bright=(uint8_t)(e->value==Bright);
        return; /* No new voice. Off does not clear a latched command. */
    }
    t->lane=e->lane;
    t->note=e->id;
    t->velocity=e->velocity;
    t->step=440.*exp2((e->value-69.)/12.)/t->rate;
    t->phase=0;
}
static int32_t process(void* data,const AyBlockV2* b) {
    const double tau=6.283185307179586;
    Tone* t=(Tone*)data;
    uint32_t i,j=0;
    if(!t || !ay_validate_block_v2(ayaori_plugin_v2(AY_ABI_V2),b))return ay_silence_v2(b,AY_INVALID);
    for(i=0;i<b->frames;i++){
        float sample=0;
        while(j<b->count && b->events[j].frame==i)apply(t,b->events+j++);
        if(t->note && t->step<.5){
            const double partial=t->bright && t->step<.25?.3:0;
            const double angle=tau*t->phase;
            sample=(float)((sin(angle)+partial*sin(2*angle))*t->velocity*t->level/(1+partial));
            t->phase+=t->step;
            if(t->phase>=1)t->phase-=1;
        }
        b->output[2*i]=b->output[2*i+1]=sample;
    }
    return AY_OK;
}
AY_V2_EXPORT const AyPluginV2* ayaori_plugin_v2(uint32_t abi) {
    static const AyPluginV2 plugin={
        AY_ABI_V2,sizeof(AyPluginV2),AY_INSTRUMENT_V2,AY_MIDI_V2,
        0,2,1,0,TONE_ID,"ToneLamp","Ayaori","1.0.0",&level,
        create,free,reset,process,get,set,save,load,NULL
    };
    return abi==AY_ABI_V2?&plugin:NULL;
}

/* Extensions are independent symbols. No host, file, buffer or widget
 * pointer is retained. The instance is still owned by the processing thread.
 */
AY_V2_EXPORT const AyKeysV1* ayaori_keys_v1(uint32_t abi) {
    static const AyKeysV1 keys={AY_EDITOR_ABI_V1,sizeof(AyKeysV1),Round,Bright};
    return abi==AY_EDITOR_ABI_V1?&keys:NULL;
}
static uint32_t capture(const void* data,uint8_t* out,uint32_t capacity) {
    const Tone* t=(const Tone*)data;
    if(!t || !out || capacity<2)return 0;
    out[0]=t->bright;
    out[1]=(uint8_t)(t->note!=0);
    return 2;
}
AY_V2_EXPORT const AyTelemetryV1* ayaori_telemetry_v1(uint32_t abi) {
    static const AyTelemetryV1 meter={AY_EDITOR_ABI_V1,sizeof(AyTelemetryV1),2,0,TONE_ID,capture};
    return abi==AY_EDITOR_ABI_V1?&meter:NULL;
}
