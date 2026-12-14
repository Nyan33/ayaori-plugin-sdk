// SPDX-License-Identifier: GPL-3.0-only
// One control, one preview owner, a copied meter and no audio-thread access.
#include "ayeditor.h"
#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" {
const AyEditorV1* ayaori_editor_v1(uint32_t);
int32_t lamp_turn(void*,float);
int32_t lamp_finish(void*,int32_t);
int32_t lamp_preview(void*,int32_t);
int32_t lamp_lit(void*);
}
namespace {
struct State {
    float level=.65f,start{};
    bool dragging=false;
    uint32_t commits=0,preview=0;
    uint8_t snapshot[2]{};
    bool available=false;
};
int32_t readLevel(void* data,uint32_t param,float* out) {
    if(!out || param!=2001)return 0;
    *out=static_cast<State*>(data)->level;
    return 1;
}
int32_t edit(void* data,uint32_t gesture,uint32_t param,float value) {
    auto& s=*static_cast<State*>(data);
    if(param!=2001 || !std::isfinite(value) || value<0 || value>1)return 0;
    if(gesture==AY_EDIT_BEGIN){
        if(s.dragging || value!=s.level)return 0;
        s.start=value;
        s.dragging=true;
        return 1;
    }
    if(!s.dragging)return 0;
    switch(gesture){
        case AY_EDIT_SET: s.level=value;return 1;
        case AY_EDIT_CANCEL: s.level=s.start;break;
        case AY_EDIT_END: s.level=value;++s.commits;break;
        default: return 0;
    }
    s.dragging=false;
    return 1;
}
int32_t preview(void* data,uint32_t id,uint32_t midi,float velocity) {
    auto& s=*static_cast<State*>(data);
    if(!id || midi>127 || !std::isfinite(velocity) || velocity<0 || velocity>1)return 0;
    if(velocity ? s.preview!=0 : s.preview!=id)return 0;
    s.preview=velocity?id:0;
    return 1;
}
uint32_t meters(void* data,uint8_t* out,uint32_t capacity) {
    const auto& s=*static_cast<State*>(data);
    if(!out || !s.available || capacity<sizeof(s.snapshot))return 0;
    std::memcpy(out,s.snapshot,sizeof(s.snapshot));
    return sizeof(s.snapshot);
}
}
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"Failed: %s\n",#x);return 1;} } while(false)

int main() {
    State state;
    AyEditorHostV1 host{AY_EDITOR_ABI_V1,sizeof(AyEditorHostV1),&state,
                        readLevel,edit,preview,meters,nullptr,0,0};
    AyEditorEntryV1 entry=ayaori_editor_v1;
    CHECK(!entry(0) && !entry(2));
    const auto* api=entry(AY_EDITOR_ABI_V1);
    CHECK(api && api->abi==1 && api->size==sizeof(*api) && !api->reserved &&
          api->meterBytes==2 && !std::strcmp(api->id,"org.ayaori.tonelamp"));
    auto invalid=host;
    invalid.edit=nullptr;
    CHECK(!api->create(&invalid));
    void* panel=api->create(&host);
    CHECK(panel && !api->visible(panel));
    CHECK(api->show(panel) && api->show(panel) && api->visible(panel));
    CHECK(lamp_turn(panel,.2f) && lamp_turn(panel,.4f) && !lamp_turn(panel,2));
    CHECK(lamp_finish(panel,1) && state.commits==1 && state.level==.4f);
    CHECK(!lamp_lit(panel));
    state.snapshot[1]=1;
    state.available=true;
    CHECK(lamp_lit(panel));
    CHECK(lamp_turn(panel,.8f) && lamp_preview(panel,1) && state.preview!=0);
    api->close(panel);
    api->close(panel);
    CHECK(!state.dragging && !state.preview && !api->visible(panel));
    CHECK(state.commits==1 && state.level==.4f);
    CHECK(api->show(panel) && lamp_preview(panel,1));
    api->destroy(panel);
    CHECK(!state.preview);
    std::puts("Editor v1: commit, rollback, snapshot, preview and reopen passed (headless).");
}
