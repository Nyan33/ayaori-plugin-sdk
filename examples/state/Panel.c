/* SPDX-License-Identifier: GPL-3.0-only
 * A widget-free editor for Reed. A snapshot belongs to ONE Apply attempt:
 * re-read before the next edit, never silently rebase a stale replacement. */
#include "aycheck_editor_state_v1.h"
#include <stdlib.h>

typedef struct Panel {
    AyEditorStateV1 service;
    AyStateStampV1 stamp;
    uint8_t* previous;
    uint32_t length;
    int visible;
} Panel;

static void discard(Panel* p) {
    free(p->previous);
    p->previous=NULL;
    p->length=0;
}
static void* create(const AyEditorHostV1* base) {
    if(!base || base->abi!=AY_EDITOR_ABI_V1 || base->size<sizeof(*base) || base->reserved ||
       !base->read || !base->edit || !base->preview || !base->meters ||
       (base->assetBytes && !base->asset))return NULL;
    return calloc(1,sizeof(Panel));
}
void* ayaori_editor_state_v1(const AyEditorHostV1* base,const AyEditorStateV1* service) {
    Panel* p;
    if(!ay_valid_state_service_v1(service))return NULL;
    p=(Panel*)create(base);
    if(p){p->service=*service;p->service.size=sizeof(p->service);}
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
static void hide(void* panel) {
    Panel* p=(Panel*)panel;
    if(p){p->visible=0;discard(p);}
}
static void destroy(void* panel) {
    hide(panel);
    free(panel);
}
const AyEditorV1* ayaori_editor_v1(uint32_t abi) {
    static const AyEditorV1 api={
        AY_EDITOR_ABI_V1,sizeof(AyEditorV1),0,0,"org.ayaori.reed",
        create,show,visible,hide,destroy
    };
    return abi==AY_EDITOR_ABI_V1?&api:NULL;
}

int32_t panel_snapshot(void* panel) {
    Panel* p=(Panel*)panel;
    uint32_t capacity;
    AyStateStampV1 hint={0};
    if(!visible(p) || !p->service.read)return 0;
    discard(p);
    capacity=p->service.read(p->service.context,&hint,NULL,0);
    if(!capacity || capacity>AY_MAX_STATE)return 0;
    p->previous=(uint8_t*)malloc(capacity);
    if(!p->previous)return 0;
    /* The query above was only a sizing hint. Use the actual snapshot. */
    p->stamp.instance=p->stamp.revision=0;
    p->length=p->service.read(p->service.context,&p->stamp,p->previous,capacity);
    if(!p->length || p->length>capacity || !p->stamp.instance || !p->stamp.revision){
        discard(p);return 0;
    }
    return 1;
}
int32_t panel_apply(void* panel,const uint8_t* bytes,uint32_t n) {
    Panel* p=(Panel*)panel;
    int32_t ok;
    if(!visible(p) || !p->previous || !ay_valid_patch_v1(bytes,n))return 0;
    ok=p->service.apply(p->service.context,&p->stamp,p->previous,p->length,bytes,n);
    discard(p);
    return ok==1;
}
