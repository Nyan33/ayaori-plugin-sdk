/* SPDX-License-Identifier: GPL-3.0-only
 * A stereo insert, not a generator. A MIDI note opens the gate; Note Off
 * closes it only after the last held placement. Disabling Gate passes audio.
 * This intentionally abrupt test gate makes single-frame timing measurable. */
#include "aystate_v2.h"
#include <stdlib.h>

enum { Gate=4101, Count=32, Tag=0x45544147 };
static const AyParam params[]={{Gate,0,AY_AUTOMATE|AY_DISCRETE,0,1,1,
                                 "Gate","Routing","Through|Gated"}};
typedef struct Note {uint32_t lane,id;} Note;
typedef struct Processor {float enabled;uint32_t held;Note notes[Count];} Processor;
static void* create(uint32_t rate){
    Processor* p;
    if(rate<8000 || rate>192000)return NULL;
    p=(Processor*)calloc(1,sizeof(Processor));
    if(p)p->enabled=1;
    return p;
}
static void reset(void* raw){((Processor*)raw)->held=0;}
static int32_t get(const void* raw,uint32_t id,float* value){
    if(!raw || !value || id!=Gate)return AY_INVALID;
    *value=((const Processor*)raw)->enabled;return AY_OK;
}
static int32_t set(void* raw,uint32_t id,float value){
    if(!raw || id!=Gate || !ay_value_v2(params,value))return AY_INVALID;
    ((Processor*)raw)->enabled=value;return AY_OK;
}
static uint32_t save(const void* raw,uint8_t* out,uint32_t cap){
    return raw?ay_save_params_v2(Tag,params,1,&((const Processor*)raw)->enabled,out,cap):0;
}
static int32_t load(void* raw,const uint8_t* src,uint32_t bytes){
    if(!raw || ay_load_params_v2(Tag,params,1,&((Processor*)raw)->enabled,src,bytes)!=AY_OK)return AY_INVALID;
    reset(raw);return AY_OK;
}
static void dispatch(Processor* p,const AyEvent* e){
    uint32_t i;
    if(e->kind==AY_PANIC){reset(p);return;}
    if(e->kind==AY_PARAMETER){p->enabled=e->value;return;}
    for(i=0;i<p->held;++i){
        if(p->notes[i].id==e->id && p->notes[i].lane==e->lane){
            if(e->kind==AY_OFF){--p->held;p->notes[i]=p->notes[p->held];}
            return;
        }
    }
    if(e->kind==AY_ON && p->held<Count){
        p->notes[p->held].lane=e->lane;p->notes[p->held].id=e->id;
        ++p->held;
    }
}
static int32_t process(void* raw,const AyBlockV2* block){
    Processor* p=(Processor*)raw;
    uint32_t i,event=0;
    if(!p || !ay_validate_block_v2(ayaori_plugin_v2(AY_ABI_V2),block))
        return ay_silence_v2(block,AY_INVALID);
    for(i=0;i<block->frames;++i){
        int open;
        while(event<block->count && block->events[event].frame==i)dispatch(p,block->events+event++);
        open=!p->enabled || p->held;
        block->output[2*i]=open?block->input[2*i]:0;
        block->output[2*i+1]=open?block->input[2*i+1]:0;
    }
    return AY_OK;
}
AY_V2_EXPORT const AyPluginV2* ayaori_plugin_v2(uint32_t abi) {
    static const AyPluginV2 api={
        AY_ABI_V2,sizeof(AyPluginV2),AY_EFFECT_V2,AY_MIDI_V2,2,2,1,0,
        "org.ayaori.pulsegate","PulseGate","Ayaori","1.0.0",params,
        create,free,reset,process,get,set,save,load,NULL
    };
    return abi==AY_ABI_V2?&api:NULL;
}
