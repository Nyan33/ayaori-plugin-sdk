/* SPDX-License-Identifier: GPL-3.0-only
 * Widget-free companion for an imaginary program bank. The host owns the
 * catalog, active patch, preview voice and undo. All calls are on the UI. */
#include "aycheck_editor_media_v1.h"
#include <stdlib.h>
#include <string.h>

typedef struct Panel {
    AyEditorHostV1 host;
    AyEditorMediaV1 service;
    AyMediaHeaderV1 snapshot;
    AyMediaRowV1 preview;
    int visible, playing;
} Panel;

static void stop(Panel* p) {
    if(p->playing){
        p->playing=0;
        p->service.audition(p->service.context,p->snapshot.instance,p->snapshot.revision,
                            p->preview.bank,p->preview.program,60,0);
    }
}

static void* create(const AyEditorHostV1* host) {
    Panel* p;
    if(!host || host->abi!=AY_EDITOR_ABI_V1 || host->size<sizeof(*host) ||
       host->reserved || !host->read || !host->edit || !host->preview ||
       !host->meters || (host->assetBytes && !host->asset))return NULL;
    p=(Panel*)calloc(1,sizeof(Panel));
    if(p){
        p->host=*host;
        p->host.asset=NULL; /* borrowed only during creation */
        p->host.assetBytes=0;
    }
    return p;
}

void* ayaori_editor_media_v1(const AyEditorHostV1* host,const AyEditorMediaV1* service) {
    Panel* p;
    if(!ay_valid_media_service_v1(service))return NULL;
    p=(Panel*)create(host);
    if(p){
        p->service=*service;
        p->service.size=sizeof(p->service);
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
static void hide(void* panel) {
    Panel* p=(Panel*)panel;
    if(p){p->visible=0;stop(p);}
}
static void destroy(void* panel) {
    hide(panel);
    free(panel);
}
const AyEditorV1* ayaori_editor_v1(uint32_t abi) {
    static const AyEditorV1 api={
        AY_EDITOR_ABI_V1,sizeof(AyEditorV1),0,0,"org.ayaori.media-example",
        create,show,visible,hide,destroy
    };
    return abi==AY_EDITOR_ABI_V1?&api:NULL;
}

/* Model a visible page, not an allocation proportional to the whole bank.
 * A failed or stale read never publishes partial rows to the caller. */
int32_t panel_refresh(void* panel,AyMediaHeaderV1* out) {
    Panel* p=(Panel*)panel;
    AyMediaHeaderV1 h={0};
    if(!visible(p) || !out || !p->service.header ||
       !p->service.header(p->service.context,&h) || !ay_valid_media_header_v1(&h))return 0;
    if(!ay_media_matches_v1(&p->snapshot,h.instance,h.revision))stop(p);
    p->snapshot=h;
    *out=h;
    return 1;
}
int32_t panel_page(void* panel,uint32_t offset,uint32_t length,AyMediaRowV1* out) {
    Panel* p=(Panel*)panel;
    AyMediaHeaderV1 key,after;
    AyMediaRowV1 page[AY_EDITOR_MEDIA_PAGE_V1]={0};
    uint32_t i;
    if(!visible(p) || !out)return 0;
    key=p->snapshot;
    if(!ay_valid_media_page_v1(&key,key.instance,key.revision,offset,length) ||
       !p->service.rows(p->service.context,key.instance,key.revision,offset,length,page))return 0;
    for(i=0;i<length;++i)if(!ay_valid_media_row_v1(&page[i]))return 0;
    if(!panel_refresh(panel,&after) || !ay_media_matches_v1(&after,key.instance,key.revision))return 0;
    memcpy(out,page,length*sizeof(*page));
    return 1;
}
int32_t panel_choose(void* panel) {
    Panel* p=(Panel*)panel;
    AyMediaHeaderV1 current;
    int32_t result;
    if(!panel_refresh(panel,&current))return -1;
    stop(p);
    result=p->service.choose(p->service.context,current.instance,current.revision,
                             current.status==AY_MEDIA_MISSING);
    if(!panel_refresh(panel,&current))return -1;
    return result;
}
int32_t panel_play(void* panel,uint32_t index) {
    Panel* p=(Panel*)panel;
    AyMediaRowV1 row;
    if(!panel_page(panel,index,1,&row))return 0;
    stop(p);
    if(!p->service.audition(p->service.context,p->snapshot.instance,p->snapshot.revision,
                            row.bank,row.program,60,.75f))return 0;
    p->playing=1;
    p->preview=row;
    return 1;
}
