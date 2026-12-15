// SPDX-License-Identifier: GPL-3.0-only
#include "aypreset.hpp"
#include "check.hpp"
#include <cstring>

namespace {
using namespace tests;
namespace p=ayaori::preset;
void resign(State& bytes){
    const auto hash=ay::digest(std::span<const uint8_t>(bytes).first(bytes.size()-64));
    std::copy(hash.begin(),hash.end(),bytes.end()-64);
}
void exercise(const Module& reed,const Module& trim){
    const auto& id=reed.metadata().id;
    const auto& other=trim.metadata().id;
    Instance source(reed,48000);
    const auto before=source.save();
    check(source.set(1001,.25f),"setting");
    const auto state=source.save();
    const auto plain=p::encode(id,state);
    check(p::decode(plain,id).state==state &&
          p::required_media(plain,id)==p::Media{},"plain decode");
    check(plain.size()==16+id.size()+state.size()+64,"plain length");
    check(std::equal(plain.begin(),plain.begin()+6,"AYP3\x01\x01"),"magic and versions");
    reject([&]{p::decode(plain,other);});
    reject([&]{p::decode(plain,"org.ayaori.reeD");});
    reject([&]{p::decode(state,id);}); // SDK 2.1 raw state, not a 2.2 file
    const State legacy{'A','Y','P','1','\n'};
    reject([&]{p::decode(legacy,id);});
    for(size_t n=0;n<plain.size();++n)
        reject([&]{p::decode(std::span<const uint8_t>(plain).first(n),id);});
    for(size_t i=0;i<plain.size();++i){
        auto bad=plain;bad[i]^=1;
        reject([&]{p::decode(bad,id);});
    }
    // A correct checksum must not make malformed semantics valid.
    for(size_t i=0;i<16;++i){
        auto bad=plain;bad[i]=255;resign(bad);
        reject([&]{p::decode(bad,id);});
    }
    auto trailing=plain;trailing.push_back(1);resign(trailing);
    reject([&]{p::decode(trailing,id);});
    for(std::string bad:{"","a.b","A.b.c","a.b..c","a.b.c.","a.b.1a","a.b.-c",
                         "a-.b.c","a.b.c-","org.ayaori.ree/d","org.ayaori.ree_d"})
        reject([&]{p::encode(bad,state);});
    const std::string nul{"a.b.c\0d",7};
    reject([&]{p::encode(nul,state);});
    reject([&]{p::encode(id,{});});
    reject([&]{p::encode(id,State(AY_MAX_STATE+1,1));});
    const auto longest="a.b."+std::string(123,'z');
    reject([&]{p::encode(longest+"x",state);});
    const auto sha=ay::digest(plain);
    const p::Media bank{"sf2",sha};
    const State large(AY_MAX_STATE,0x52);
    const auto biggest=p::encode(longest,large,bank);
    check(biggest.size()==p::max_bytes && p::decode(biggest,longest,bank).state==large,"upper bound");
    auto excess=biggest;excess.push_back(0);
    reject([&]{p::required_media(excess,longest);});
    reject([&]{p::encode(id,state,{"wav",sha});});
    reject([&]{p::encode(id,state,{"",sha});});
    reject([&]{p::encode(id,state,{"sf2",{}});});
    reject([&]{p::encode(id,state,{"nrb",std::string(64,'F')});});
    reject([&]{p::encode(id,state,{"kinu",sha.substr(1)});});
    reject([&]{p::decode(plain,id,bank);});
    for(const char* type:{"sf2","nrb","kinu","bank"}){
        const p::Media expected{type,sha};
        const auto encoded=p::encode(id,state,expected);
        check(p::required_media(encoded,id)==expected && p::decode(encoded,id,expected).state==state,
              "media roundtrip");
        check(encoded.size()==plain.size()+64,"digest only");
        reject([&]{p::decode(encoded,id);});
        reject([&]{p::decode(encoded,id,{type,ay::digest(state)});});
        reject([&]{p::decode(encoded,id,{expected.kind=="nrb"?"kinu":"nrb",sha});});
        auto malformed=encoded;malformed[16+id.size()]='G';resign(malformed);
        reject([&]{p::required_media(malformed,id);});
    }
    // Reject a foreign envelope even if its raw bytes WOULD load. Conversely
    // valid framing never authorizes malformed DSP bytes. No live mutation.
    Instance restored(reed,48000);
    auto apply=[&](const State& file){
        const auto patch=p::decode(file,id);
        Instance staged(reed,48000);
        check(staged.load(patch.state),"bad processor state");
        check(restored.load(staged.save()),"commit failed");
    };
    reject([&]{apply(p::encode(other,state));});
    reject([&]{apply(p::encode(id,State{42}));});
    check(restored.save()==before,"rejection mutated current state");
    apply(plain);
    check(restored.save()==state,"good state missing");
    std::cout<<"Canonical AYP3: identity, schema, complete frame, digest, typed media and processor checks OK\n";
}
}
int main(int argc,char** argv){return tests::run(argc,argv,exercise);}
