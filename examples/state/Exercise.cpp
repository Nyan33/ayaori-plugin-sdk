// SPDX-License-Identifier: GPL-3.0-only
// One control-thread owner; no concurrent processing. The C editor gets
// host callbacks, not a pointer to a processor or permission to load code.
#include "aycheck_editor_state_v1.h"
#include "ayplug_v2.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>

extern "C" {
const AyEditorV1* ayaori_editor_v1(uint32_t);
void* ayaori_editor_state_v1(const AyEditorHostV1*,const AyEditorStateV1*);
int32_t panel_snapshot(void*);
int32_t panel_apply(void*,const uint8_t*,uint32_t);
}
static_assert(std::is_same_v<decltype(&ayaori_editor_state_v1),AyCreateStateEditorV1>);
namespace {
using Patch=std::vector<uint8_t>;
const AyPluginV2& api=*ayaori_plugin_v2(AY_ABI_V2); // linked Reed
using Processor=std::unique_ptr<void,decltype(api.destroy)>;
Processor create(){
    Processor value(api.create(48000),api.destroy);
    if(!value)throw std::runtime_error("create failed");
    return value;
}
Patch save(const Processor& p){
    const auto n=api.save(p.get(),nullptr,0);
    if(!n || n>AY_MAX_STATE)throw std::runtime_error("invalid patch size");
    Patch result(n);
    if(api.save(p.get(),result.data(),n)!=n)throw std::runtime_error("save failed");
    return result;
}
struct Track {
    AyStateStampV1 key{42,1};
    Processor active=create();
    Patch current=save(active);
    std::vector<Patch> history;
    bool gesture=false,busy=false;
    void (*duringValidation)(Track&)=nullptr;
    void undo(){
        auto restored=create();
        const auto& prior=history.back();
        if(api.load(restored.get(),prior.data(),uint32_t(prior.size()))!=AY_OK)
            throw std::runtime_error("cannot undo");
        current.swap(history.back());history.pop_back();
        active.swap(restored);++key.revision;
    }
};
uint32_t readPatch(void* ctx,AyStateStampV1* stamp,uint8_t* dst,uint32_t capacity){
    const auto& t=*static_cast<Track*>(ctx);
    if(!stamp || !t.key.instance || !t.key.revision || t.busy || t.gesture ||
       (dst ? (capacity<t.current.size() || capacity>AY_MAX_STATE) : capacity!=0))return 0;
    if(dst)std::memcpy(dst,t.current.data(),t.current.size());
    *stamp=t.key;
    return uint32_t(t.current.size());
}
int32_t applyPatch(void* ctx,const AyStateStampV1* stamp,const uint8_t* expected,uint32_t count,
                   const uint8_t* bytes,uint32_t size) try {
    auto& t=*static_cast<Track*>(ctx);
    if(t.gesture || t.busy || !ay_valid_patch_v1(bytes,size) ||
       !ay_state_matches_v1(&t.key,t.current.data(),uint32_t(t.current.size()),stamp,expected,count))return 0;
    struct Busy { bool& flag; ~Busy(){flag=false;} } guard{t.busy};
    t.busy=true;
    const auto key=*stamp;
    const Patch old(expected,expected+count),replacement(bytes,bytes+size);
    if(old==replacement)return 1;
    auto staged=create();
    if(api.load(staged.get(),replacement.data(),size)!=AY_OK)return 0;
    auto canonical=save(staged); // e.g. a legacy patch may have migrated
    if(t.duringValidation)t.duringValidation(t);
    if(t.gesture || !ay_state_matches_v1(&t.key,t.current.data(),uint32_t(t.current.size()),
                                          &key,old.data(),count))return 0;
    if(canonical==t.current)return 1;
    if(t.key.revision==UINT64_MAX)return 0; // retire exhausted identities
    t.history.push_back(old); // last potentially throwing operation
    t.current.swap(canonical);t.active.swap(staged);++t.key.revision;
    return 1;
} catch(...){return 0;}
}
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"%d: %s\n",__LINE__,#x);return 1;} } while(false)

int main(){
    Track t;
    const AyEditorHostV1 base{AY_EDITOR_ABI_V1,sizeof(AyEditorHostV1),nullptr,
        [](void*,uint32_t,float*)->int32_t{return 0;},
        [](void*,uint32_t,uint32_t,float)->int32_t{return 0;},
        [](void*,uint32_t,uint32_t,float)->int32_t{return 0;},
        [](void*,uint8_t*,uint32_t)->uint32_t{return 0;},nullptr,0,0};
    const AyEditorStateV1 service{AY_EDITOR_STATE_ABI_V1,sizeof(AyEditorStateV1),&t,readPatch,applyPatch};
    const auto* ui=ayaori_editor_v1(AY_EDITOR_ABI_V1);
    CHECK(ui && !std::strcmp(ui->id,api.id) && !ayaori_editor_v1(0) && !ayaori_editor_v1(2));
    const AyCreateStateEditorV1 make=ayaori_editor_state_v1;
    auto* ordinary=ui->create(&base);
    CHECK(ordinary && ui->show(ordinary) && !panel_snapshot(ordinary));
    ui->destroy(ordinary);
    CHECK(!make(nullptr,&service) && !make(&base,nullptr));
    auto bad=service;bad.abi=2;CHECK(!make(&base,&bad));
    bad=service;--bad.size;CHECK(!make(&base,&bad));
    bad=service;bad.apply=nullptr;CHECK(!make(&base,&bad));
    bad=service;bad.read=nullptr;CHECK(!make(&base,&bad));
    auto* panel=make(&base,&service);
    CHECK(panel && !panel_snapshot(panel) && ui->show(panel));
    auto temp=create();
    CHECK(api.set(temp.get(),1001,0)==AY_OK && api.set(temp.get(),1002,.95f)==AY_OK);
    auto muted=save(temp);
    const auto original=t.current;
    const auto n=uint32_t(muted.size());
    Patch boundary(AY_MAX_STATE,123);
    CHECK(ay_state_matches_v1(&t.key,boundary.data(),AY_MAX_STATE,&t.key,boundary.data(),AY_MAX_STATE));
    CHECK(!ay_valid_patch_v1(nullptr,1) && !ay_valid_patch_v1(boundary.data(),0));
    CHECK(!ay_valid_patch_v1(boundary.data(),AY_MAX_STATE+1));
    AyStateStampV1 untouched{88,99};
    CHECK(!readPatch(&t,&untouched,boundary.data(),n-1) && boundary[0]==123 && untouched.instance==88);
    CHECK(!readPatch(&t,nullptr,nullptr,0) && !readPatch(&t,&untouched,nullptr,1));
    CHECK(!readPatch(&t,&untouched,boundary.data(),UINT32_MAX));
    auto before=t.key,other=t.key;++other.instance;
    CHECK(!applyPatch(&t,&other,original.data(),n,muted.data(),n));
    CHECK(!applyPatch(&t,&before,muted.data(),n,muted.data(),n));
    CHECK(!applyPatch(&t,&before,original.data(),n,nullptr,n));
    CHECK(!applyPatch(&t,&before,original.data(),n,muted.data(),UINT32_MAX));
    CHECK(panel_snapshot(panel) && !panel_apply(panel,muted.data(),n-1));
    CHECK(panel_snapshot(panel) && panel_apply(panel,original.data(),n)); // no-op
    CHECK(panel_snapshot(panel));
    t.gesture=true;
    CHECK(!panel_apply(panel,muted.data(),n) && !panel_snapshot(panel));t.gesture=false;
    CHECK(t.current==original && save(t.active)==original && t.history.empty() && t.key.revision==1);
    CHECK(panel_snapshot(panel));
    t.duringValidation=[](Track& track){++track.key.revision;};
    CHECK(!panel_apply(panel,muted.data(),n) && t.current==original && t.history.empty());
    t.duringValidation=nullptr;
    CHECK(panel_snapshot(panel) && panel_apply(panel,muted.data(),n));
    CHECK(!panel_apply(panel,muted.data(),n) && t.current==muted && t.history.size()==1);
    muted[0]^=1; // caller can immediately reuse its buffer
    CHECK(t.current==save(t.active) && t.current!=muted);
    AyEvent note{0,AY_ON,0,1,0,69,1,0};
    std::array<float,512> stereo{};
    const AyBlockV2 block{sizeof(AyBlockV2),256,0,nullptr,stereo.data(),&note,1,0};
    CHECK(api.process(t.active.get(),&block)==AY_OK && stereo[150]==0);
    t.undo();
    CHECK(t.history.empty() && t.current==original && t.key.revision==4);
    CHECK(api.process(t.active.get(),&block)==AY_OK && stereo[150]!=0);
    muted[0]^=1;
    CHECK(!applyPatch(&t,&before,original.data(),n,muted.data(),n)); // ABA: identical old bytes
    CHECK(panel_snapshot(panel));
    ui->close(panel);ui->close(panel);
    CHECK(ui->show(panel) && !panel_apply(panel,muted.data(),n));
    ui->destroy(panel);
    std::puts("State editor v1: CAS, stale/foreign, invalid, rollback, undo, actual Reed audio and fallback OK");
}
