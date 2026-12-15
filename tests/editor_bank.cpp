// SPDX-License-Identifier: GPL-3.0-only
// Exercise generated medium -> host-owned bytes -> trusted processor ->
// project storage. All work happens while stopped, never in process().
#include "aycheck_editor_bank_v1.h"
#include "check.hpp"
#include "media.hpp"
#include "plugin_data.hpp"
#include "reference/digest.hpp"
#include <chrono>
#include <cstring>
#include <utility>

namespace {
using namespace tests;
struct Binding {
    BankPtr bank;
    State patch;
    std::unique_ptr<Instance> processor;
};
struct Slot {
    const Module& module;
    AyBankHeaderV1 key{19,1,AY_BANK_EMPTY,0,0,{}};
    Binding current;
    std::vector<Binding> history;
    BankPtr answer;
    bool busy=false,gesture=false;
    void (*duringValidation)(Slot&)=nullptr;

    explicit Slot(const Module& m):module(m){
        current.processor=std::make_unique<Instance>(module,48000);
        current.patch=current.processor->save();
    }
    void changed() noexcept {
        ++key.revision;
        key.status=current.bank?AY_BANK_READY:AY_BANK_EMPTY;
        key.bytes=current.bank?current.bank->bytes().size():0;
        if(current.bank)std::memcpy(key.sha256,current.bank->view().sha256,32);
        else std::memset(key.sha256,0,32);
    }
    void undo(){
        current=std::move(history.back());history.pop_back();changed();
    }
    void missing(){
        // Reopened project whose external file was not found. Keep the patch.
        current.bank.reset();current.processor.reset();
        ++key.revision;key.bytes=0;key.status=AY_BANK_MISSING;
    }
    bool commit(const AyBankHeaderV1& expected,BankPtr bank,bool relink=false){
        if(busy || gesture || !bank || key.revision==UINT64_MAX ||
           !ay_bank_matches_v1(&key,&expected))return false;
        struct Guard { bool& busy; ~Guard(){busy=false;} } guard{busy};
        busy=true;
        if(relink && std::memcmp(expected.sha256,bank->view().sha256,32))return false;
        if(current.bank && current.bank->key()==bank->key())return true;
        Binding next{std::move(bank),{},std::make_unique<Instance>(module,48000)};
        if(!next.processor->bind(next.bank))return false;
        if(relink && !next.processor->load(current.patch))return false;
        next.patch=next.processor->save();
        if(duringValidation)duringValidation(*this);
        if(gesture || !ay_bank_matches_v1(&key,&expected))return false;
        history.emplace_back(std::move(current));
        current=std::move(next);changed();
        return true;
    }
    float render(){
        float out[2]{};
        AyBlockV2 block{sizeof(block),1,0,nullptr,out,nullptr,0,0};
        check(current.processor->process(block)==AY_OK,"render failed");
        return out[0];
    }
};

int32_t header(void* user,AyBankHeaderV1* out){
    auto& t=*static_cast<Slot*>(user);
    if(!out || t.busy || !ay_valid_bank_header_v1(&t.key))return 0;
    *out=t.key;return 1;
}
int32_t readBank(void* user,const AyBankHeaderV1* expected,uint8_t* out,uint64_t capacity){
    auto& t=*static_cast<Slot*>(user);
    if(t.busy || !ay_valid_bank_copy_v1(&t.key,expected,out,capacity) || !t.current.bank ||
       t.current.bank->bytes().size()!=capacity)return 0;
    std::memcpy(out,t.current.bank->bytes().data(),size_t(capacity));
    return 1;
}
int32_t choose(void* user,const AyBankHeaderV1* expected,uint32_t relink) try {
    auto& t=*static_cast<Slot*>(user);
    if(t.busy || t.gesture || !ay_bank_matches_v1(&t.key,expected) ||
       relink>1 || bool(relink)!=(expected->status==AY_BANK_MISSING))return -1;
    const auto key=*expected;
    if(!t.answer)return 0; // simulated host dialog cancellation
    return t.commit(key,t.answer,relink!=0)?1:-1;
} catch(...){return -1;}
int32_t apply(void* user,const AyBankHeaderV1* expected,const uint8_t* src,uint64_t length) try {
    auto& t=*static_cast<Slot*>(user);
    if(t.busy || t.gesture || !ay_valid_bank_apply_v1(&t.key,expected,src,length))return 0;
    const auto key=*expected;
    return t.commit(key,Bank::copy({src,size_t(length)}));
} catch(...){return 0;}

void exercise(const fs::path& project,const Module& m){
    Slot t(m);
    const AyEditorBankV1 b{AY_EDITOR_BANK_ABI_V1,sizeof(AyEditorBankV1),&t,header,readBank,choose,apply};
    check(ay_valid_bank_service_v1(&b),"missing callbacks");
    auto bad=b;bad.abi=2;check(!ay_valid_bank_service_v1(&bad),"unknown service");
    bad=b;--bad.size;check(!ay_valid_bank_service_v1(&bad),"short table");
    bad=b;bad.read=nullptr;check(!ay_valid_bank_service_v1(&bad),"missing read");
    bad=b;bad.apply=nullptr;check(!ay_valid_bank_service_v1(&bad),"missing apply");
    AyBankHeaderV1 key{};
    check(!ay_valid_bank_header_v1(&key) && b.header(&t,&key),"initial target");
    check(key.status==AY_BANK_EMPTY && !b.choose(&t,&key,0) && b.choose(&t,&key,1)==-1,"cancel/empty");
    State generated(AY_MAX_STATE*16,31); // 2 MiB: not a small state
    std::memcpy(generated.data(),"PCM@",4);
    const auto hash=ay::digest(generated);
    const auto size=generated.size();
    auto offer=[&]{return b.apply(&t,&key,generated.data(),size);};
    auto foreign=key;++foreign.instance;
    check(!b.apply(&t,&foreign,generated.data(),size) && !b.apply(&t,nullptr,generated.data(),size),"foreign");
    check(!b.apply(&t,&key,nullptr,size) && !b.apply(&t,&key,generated.data(),0) &&
          !b.apply(&t,&key,generated.data(),UINT64_MAX),"invalid sizes");
    auto invalid=key;invalid.reserved=1;
    check(!ay_valid_bank_header_v1(&invalid),"bad reserved");
    invalid=key;invalid.sha256[0]=1;check(!ay_valid_bank_header_v1(&invalid),"empty with digest");
    invalid=key;invalid.status=AY_BANK_READY;invalid.bytes=AY_MAX_MEDIA_V2+1ull;
    check(!ay_valid_bank_header_v1(&invalid),"oversize");
    invalid.bytes=AY_MAX_MEDIA_V2;check(ay_valid_bank_header_v1(&invalid),"valid upper bound");
    t.gesture=true;check(!offer(),"open gesture");t.gesture=false;
    t.busy=true;check(!offer(),"recursive edit");t.busy=false;
    generated[0]='X';check(!offer(),"bad encoding");generated[0]='P';
    t.duringValidation=[](Slot& s){++s.key.revision;};
    check(!offer() && !t.render() && t.history.empty() && !t.current.bank,"stale at commit");
    t.duringValidation=nullptr;
    check(b.header(&t,&key) && offer() && !offer(),"commit or stale acceptance");
    check(b.header(&t,&key) && offer() && t.history.size()==1 && t.key.revision==3,"no-op");
    generated[3]=16;
    check(t.current.bank->key()==hash && t.render()==.25f,"borrowed editor storage escaped");
    State read(size,123);
    foreign=key;foreign.sha256[2]^=1;
    check(!b.read(&t,&foreign,read.data(),size) && !b.read(&t,&key,read.data(),size-1) &&
          !b.read(&t,&key,read.data(),size+1) && read.front()==123,"partial read");
    check(b.read(&t,&key,read.data(),size) && ay::digest(read)==hash,"exact editor copy");
    check(offer() && t.render()==.0625f && t.history.size()==2,"replace");
    t.undo();
    check(t.render()==.25f && !offer() && t.history.size()==1,"undo and stale generation");
    check(!fs::exists(project/"media"),"unrequested persistence");
    const auto immutable=t.current.bank;
    const auto originalPatch=t.current.patch;
    {
        using namespace ayaori::portable;
        const auto place=Location::external(project/"Sampler.ayplug","org.ayaori.sampler");
        const auto leaf=hash+".bin";
        const auto file=place.file(Kind::Media,leaf);
        check(!place.present(Kind::Media) && !fs::exists(file.parent_path()),"lookup created a folder");
        reject([&]{place.file(Kind::Media,"not-a-key.bin");});
        reject([&]{place.file(Kind::Media,std::string(64,'F')+".bin");});
        reject([&]{place.saveNew(Kind::Media,leaf,immutable->bytes());});
#ifdef _WIN32
        if(!detail::windowsDrive(detail::utf8(project))){
            reject([&]{place.prepareMediaRoot();});
        }else
#endif
        {
            MediaStore portable(place.prepareMediaRoot(),size);
            portable.persist(immutable).get();
            check(place.present(Kind::Media) && file.parent_path().filename()=="media" &&
                  file.parent_path().parent_path()==place.directory().parent_path() &&
                  Bank::read(file)->key()==hash,"portable media layout or recall");
        }
    }
    {
        MediaStore store(project,size);
        reject([&]{store.persist({}).get();});
        reject([&]{Bank::copy({});});
        check(store.persist(immutable).get()==immutable,"persist changed owner");
        check(store.persist(immutable).get()==immutable,"duplicate uses additional quota");
        reject([&]{store.persist(Bank::copy(generated)).get();});
    }
    {
        MediaStore tiny(project,size-1);
        reject([&]{tiny.persist(immutable).get();}); // quota even when already on disk
    }
    const auto file=project/"media"/(hash+".bin");
    reject([&]{Bank::read(file,size-1);});
    reject([&]{Bank::read(file,0);});
    t.missing();
    check(b.header(&t,&key) && key.status==AY_BANK_MISSING && !offer(),"missing auto-overwrite");
    t.answer=Bank::copy(generated);
    check(b.choose(&t,&key,1)==-1 && t.current.patch==originalPatch && !t.current.bank,"wrong relink");
    t.answer=Bank::read(file);
    check(b.choose(&t,&key,1)==1 && t.render()==.25f && t.current.patch==originalPatch,"verified relink");
    check(b.choose(&t,&key,1)==-1 && t.history.size()==2,"stale relink");
    std::fstream(file,std::ios::binary|std::ios::in|std::ios::out).put('X');
    MediaStore store(project);
    reject([&]{store.persist(immutable).get();});
    check(std::ifstream(file,std::ios::binary).get()=='X',"replaced an existing file");
    std::cout<<"Generated bank: 2 MiB copy, approved bind, no-op/undo, quota, relink, persistence OK\n";
}
}
int main(int argc,char** argv) try {
    check(argc==3,"pass Bank package and scratch");
    Module m(trusted(argv[1]));
    auto root=fs::absolute(argv[2])/("bank-editor-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directories(root),"new scratch required");exercise(fs::canonical(root),m);return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
