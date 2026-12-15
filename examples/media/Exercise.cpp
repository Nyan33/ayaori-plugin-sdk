// SPDX-License-Identifier: GPL-3.0-only
// Compile-time test double. No shared objects, file dialogs or sound banks.
#include "aycheck_editor_media_v1.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <type_traits>

extern "C" {
const AyEditorV1* ayaori_editor_v1(uint32_t);
void* ayaori_editor_media_v1(const AyEditorHostV1*,const AyEditorMediaV1*);
int32_t panel_refresh(void*,AyMediaHeaderV1*);
int32_t panel_page(void*,uint32_t,uint32_t,AyMediaRowV1*);
int32_t panel_choose(void*);
int32_t panel_play(void*,uint32_t);
}
static_assert(std::is_same_v<decltype(&ayaori_editor_media_v1),AyCreateMediaEditorV1>);

namespace {
enum class Request { cancel, wrongDigest, changedDuringPrompt, accept };

struct Catalog {
    AyMediaHeaderV1 state{103,1,AY_MEDIA_EMPTY,0,{}};
    Request request=Request::cancel;
    unsigned prompts=0,stops=0,preview=0,undo=0;
    bool brokenRow=false,changedDuringRead=false;
    void replace(bool missing=false) {
        if(preview){preview=0;++stops;} // retire THIS preview before invalidation
        ++state.revision;
        state.count=missing?0:257;
        state.status=missing?AY_MEDIA_MISSING:AY_MEDIA_READY;
        constexpr char label[]="Example.bank";
        std::memcpy(state.label,label,sizeof(label));
    }
};

int32_t header(void* user,AyMediaHeaderV1* out) {
    if(!out)return 0;
    *out=static_cast<Catalog*>(user)->state;
    return 1;
}
int32_t rows(void* user,uint64_t id,uint64_t rev,uint32_t start,uint32_t size,AyMediaRowV1* out) {
    auto& c=*static_cast<Catalog*>(user);
    if(!out || !ay_valid_media_page_v1(&c.state,id,rev,start,size))return 0;
    for(uint32_t i=0;i<size;++i){
        const auto n=start+i;
        out[i]={n/128,n%128,"Program"};
    }
    if(c.brokenRow)out[size-1].program=128;
    if(c.changedDuringRead)c.replace();
    return 1;
}
int32_t choose(void* user,uint64_t id,uint64_t rev,uint32_t relink) {
    auto& c=*static_cast<Catalog*>(user);
    if(!ay_media_matches_v1(&c.state,id,rev) || relink>1 ||
       bool(relink)!=(c.state.status==AY_MEDIA_MISSING))return -1;
    ++c.prompts;
    // Simulate the outcome of an explicit host dialog and worker validation.
    if(c.request==Request::cancel)return 0;
    if(c.request==Request::wrongDigest)return -1;
    if(c.request==Request::changedDuringPrompt)c.replace(true);
    if(!ay_media_matches_v1(&c.state,id,rev))return -1;
    c.replace();
    ++c.undo;
    return 1;
}
int32_t audition(void* user,uint64_t id,uint64_t rev,uint32_t bank,uint32_t program,
                 uint32_t note,float v) {
    auto& c=*static_cast<Catalog*>(user);
    if(!ay_valid_media_audition_v1(&c.state,id,rev,bank,program,note,v))return 0;
    const auto index=bank*128+program;
    if(index>=c.state.count)return 0;
    const auto voice=1+index*128+note;
    if(v==0){
        if(c.preview!=voice)return 0;
        ++c.stops;
        c.preview=0;
    }else{
        if(c.preview)return 0;
        c.preview=voice;
    }
    return 1;
}
}
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"%d: %s\n",__LINE__,#x);return 1;} } while(false)

int main() {
    Catalog c;
    // The test panel needs no parameter gestures, meters or ordinary preview.
    const AyEditorHostV1 base{AY_EDITOR_ABI_V1,sizeof(AyEditorHostV1),nullptr,
        [](void*,uint32_t,float*)->int32_t{return 0;},
        [](void*,uint32_t,uint32_t,float)->int32_t{return 0;},
        [](void*,uint32_t,uint32_t,float)->int32_t{return 0;},
        [](void*,uint8_t*,uint32_t)->uint32_t{return 0;},nullptr,0,0};
    const AyEditorMediaV1 service{AY_EDITOR_MEDIA_ABI_V1,sizeof(AyEditorMediaV1),
                                  &c,header,rows,choose,audition};
    CHECK(!ayaori_editor_v1(0) && !ayaori_editor_v1(2));
    const auto* ui=ayaori_editor_v1(AY_EDITOR_ABI_V1);
    CHECK(ui && ui->size==sizeof(*ui) && !std::strcmp(ui->id,"org.ayaori.media-example"));
    AyMediaHeaderV1 h{};
    auto* ordinary=ui->create(&base); // host without media support
    CHECK(ordinary && ui->show(ordinary) && !panel_refresh(ordinary,&h));
    CHECK(panel_choose(ordinary)==-1 && !c.prompts && !panel_play(ordinary,0));
    ui->destroy(ordinary);

    const AyCreateMediaEditorV1 make=ayaori_editor_media_v1;
    CHECK(!make(nullptr,&service) && !make(&base,nullptr));
    auto bad=service;
    bad.abi=2;CHECK(!make(&base,&bad));
    bad=service;bad.size--;CHECK(!make(&base,&bad));
    bad=service;bad.header=nullptr;CHECK(!make(&base,&bad));
    bad=service;bad.rows=nullptr;CHECK(!make(&base,&bad));
    bad=service;bad.choose=nullptr;CHECK(!make(&base,&bad));
    bad=service;bad.audition=nullptr;CHECK(!make(&base,&bad));

    auto* panel=make(&base,&service);
    CHECK(panel && !ui->visible(panel) && ui->show(panel));
    CHECK(panel_refresh(panel,&h) && h.status==AY_MEDIA_EMPTY && !h.count);
    CHECK(panel_choose(panel)==0 && c.prompts==1 && c.state.revision==1);
    c.request=Request::accept;
    CHECK(panel_choose(panel)==1 && c.undo==1 && panel_refresh(panel,&h));
    CHECK(h.count==257 && h.status==AY_MEDIA_READY && h.revision==2);
    std::array<AyMediaRowV1,AY_EDITOR_MEDIA_PAGE_V1> page{};
    for(uint32_t i=0;i<h.count;i+=AY_EDITOR_MEDIA_PAGE_V1){
        const auto n=std::min(AY_EDITOR_MEDIA_PAGE_V1,h.count-i);
        CHECK(panel_page(panel,i,n,page.data()));
        for(uint32_t j=0;j<n;++j)CHECK(page[j].bank*128+page[j].program==i+j);
    }
    CHECK(!panel_page(panel,0,129,page.data()) && !panel_page(panel,256,2,page.data()));
    CHECK(!panel_page(panel,0,1,nullptr));
    CHECK(!rows(&c,h.instance,h.revision,UINT32_MAX,1,page.data()));
    CHECK(!rows(&c,h.instance+1,h.revision,0,1,page.data()));
    CHECK(choose(&c,h.instance+1,h.revision,0)==-1 && c.prompts==2);
    CHECK(!audition(&c,h.instance,h.revision,2,1,60,1)); // not in this bank
    CHECK(panel_play(panel,256) && c.preview && c.undo==1);
    CHECK(!audition(&c,h.instance,h.revision,2,0,61,0) && c.preview);
    ui->close(panel);ui->close(panel);
    CHECK(!c.preview && c.stops==1 && !panel_play(panel,0));
    CHECK(ui->show(panel) && panel_play(panel,0));

    c.replace(true);
    CHECK(!c.preview && c.stops==2 && !panel_play(panel,0));
    CHECK(!rows(&c,h.instance,h.revision,0,1,page.data()));
    CHECK(choose(&c,h.instance,h.revision,1)==-1 && c.prompts==2);
    CHECK(!audition(&c,h.instance,h.revision,0,0,60,1));
    CHECK(panel_refresh(panel,&h) && h.status==AY_MEDIA_MISSING && !h.count);
    c.request=Request::wrongDigest;
    CHECK(panel_choose(panel)==-1 && c.undo==1 && c.state.revision==h.revision);
    c.request=Request::changedDuringPrompt;
    CHECK(panel_choose(panel)==-1 && c.undo==1 && c.state.status==AY_MEDIA_MISSING);
    c.request=Request::accept;
    CHECK(panel_choose(panel)==1 && c.undo==2 && c.state.status==AY_MEDIA_READY);

    c.brokenRow=true;
    page[0].bank=999;
    CHECK(!panel_page(panel,0,128,page.data()) && page[0].bank==999);
    c.brokenRow=false;c.changedDuringRead=true;
    CHECK(!panel_page(panel,0,128,page.data()) && page[0].bank==999);
    c.changedDuringRead=false;
    CHECK(panel_play(panel,1) && c.preview && c.undo==2);
    ui->destroy(panel);
    CHECK(!c.preview && c.stops==3 && c.undo==2);
    std::puts("Media editor v1: open, page 128+128+1, preview, fallback, stale, relink and close OK");
}
