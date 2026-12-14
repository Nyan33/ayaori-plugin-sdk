/* SPDX-License-Identifier: GPL-3.0-only
 * Widget-free companion contract exercise, not a GUI module. These functions
 * stand in for the adapter behind a real toolkit's slider and preview key.
 */
#include "ayeditor.h"
#include <stdlib.h>

enum { Level=2001, PreviewId=1 };
typedef struct Panel {
    AyEditorHostV1 host;
    float start;
    int32_t visible, dragging, playing;
} Panel;

static void* create(const AyEditorHostV1* host) {
    Panel* p;
    if(!host || host->abi!=AY_EDITOR_ABI_V1 || host->size!=sizeof(*host) ||
       host->reserved || !host->read || !host->edit || !host->preview ||
       !host->meters || (host->assetBytes && !host->asset))return NULL;
    p=(Panel*)calloc(1,sizeof(Panel));
    if(p){
        p->host=*host;
        /* A graphical companion would copy/decode any required asset now. */
        p->host.asset=NULL;
        p->host.assetBytes=0;
    }
    return p;
}
static int32_t show(void* panel) {
    if(!panel)return 0;
    ((Panel*)panel)->visible=1;
    return 1;
}
static int32_t visible(const void* panel) {
    return panel && ((const Panel*)panel)->visible;
}

/* Model the actual user actions, not a driver for an untrusted plug-in. */
int32_t lamp_turn(void* panel,float value) {
    Panel* p=(Panel*)panel;
    if(!visible(p))return 0;
    if(!p->dragging){
        if(!p->host.read(p->host.context,Level,&p->start) ||
           !p->host.edit(p->host.context,AY_EDIT_BEGIN,Level,p->start))return 0;
        p->dragging=1;
    }
    return p->host.edit(p->host.context,AY_EDIT_SET,Level,value);
}
int32_t lamp_finish(void* panel,int32_t commit) {
    Panel* p=(Panel*)panel;
    float current=0;
    if(!p || !p->dragging)return 0;
    if(commit && !p->host.read(p->host.context,Level,&current))commit=0;
    p->dragging=0;
    return p->host.edit(p->host.context,commit?AY_EDIT_END:AY_EDIT_CANCEL,
                        Level,commit?current:p->start);
}
int32_t lamp_preview(void* panel,int32_t on) {
    Panel* p=(Panel*)panel;
    if(!visible(p) || p->playing==on)return 0;
    if(!p->host.preview(p->host.context,PreviewId,69,on?.8f:0))return 0;
    p->playing=on;
    return 1;
}
int32_t lamp_lit(void* panel) {
    uint8_t bytes[2];
    Panel* p=(Panel*)panel;
    if(!visible(p) || p->host.meters(p->host.context,bytes,2)!=2)return 0;
    return bytes[1]!=0;
}
static void hide(void* panel) {
    Panel* p=(Panel*)panel;
    if(!visible(p))return;
    if(p->dragging)lamp_finish(p,0);
    if(p->playing)lamp_preview(p,0);
    p->visible=0;
}
static void destroy(void* panel) {
    hide(panel);
    free(panel);
}
const AyEditorV1* ayaori_editor_v1(uint32_t abi) {
    static const AyEditorV1 api={
        AY_EDITOR_ABI_V1,sizeof(AyEditorV1),2,0,"org.ayaori.tonelamp",
        create,show,visible,hide,destroy
    };
    return abi==AY_EDITOR_ABI_V1?&api:NULL;
}
