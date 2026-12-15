// SPDX-License-Identifier: GPL-3.0-only
#include "media.hpp"
#include "preset.hpp"
#include "aypreset.hpp"
#include "include/ayaori/plugin_data.hpp"
#include "sequence.hpp"
#include "reference/wav.hpp"
#include <array>
#include <charconv>
#include <cstdlib>
#include <iostream>

namespace {
using namespace ayaori::sdk;
using ay::check;
using ayaori::portable::Location;
using ayaori::portable::Kind;
using ayaori::portable::detail::utf8;
constexpr uint32_t rate=48000,step=6000,duration=32*step+rate/4;
constexpr auto usage=R"(ayplug list <absolute-directory>
ayplug paths <absolute-package>
ayplug probe <absolute-package> <trusted-sha256>
ayplug import <absolute-project> <absolute-bank-file>
ayplug render <absolute-instrument> <pin> <absolute-effect> <pin> <new.wav>
  [--project <absolute-project>] [--bank source|insert <key>]
  [--load <patch>] [--save <new-patch>]
  [--load-preset source|insert <name.aypreset>]
  [--load-factory source|insert <name.aypreset>]
  [--save-preset source|insert <new-name.aypreset>]
  [--save-with-audio source|insert <new-name.aypreset>]
  [--set source|insert <parameter-id> <value>]
  [--at <sample> source|insert <parameter-id> <value>]
  [--insert-note <start-sample> <length> <channel-0..15> <key> <velocity-1..127>]
Use trusted, immutable local builds only. list and paths read metadata, not code.
Per-module presets are bare .aypreset filenames beside each package, not project paths.
)";
struct Event {bool insert;uint32_t id;float value;};
struct Options {
    fs::path project,load,save,saveName;
    std::array<fs::path,2> loadNames;
    std::array<bool,2> factory{};
    bool saveInsert=false,withAudio=false;
    std::string source_key,insert_key;
    std::vector<Event> values;
    Events source,insert;
};
uint32_t integer(std::string_view s) {
    uint32_t value{};auto end=s.data()+s.size();auto r=std::from_chars(s.data(),end,value);
    check(r.ec==std::errc{} && r.ptr==end,"expected an unsigned integer");return value;
}
float decimal(const char* s) {
    char* end=nullptr;float value=std::strtof(s,&end);
    check(end!=s && !*end && std::isfinite(value),"invalid value");return value;
}
Options options(int argc,char** argv) {
    Options out;
    int i=7;
    uint32_t nextInsertId=1;
    auto next=[&](){check(i<argc,"incomplete option");return argv[i++];};
    auto insert=[&](){
        std::string_view label=next();
        check(label=="insert" || label=="source","expected source or insert");return label=="insert";
    };
    while(i<argc) {
        std::string_view flag=next();
        if(flag=="--load")out.load=next();
        else if(flag=="--save")out.save=next();
        else if(flag=="--save-preset" || flag=="--load-preset" ||
                flag=="--load-factory" || flag=="--save-with-audio") {
            const bool effect=insert();
            const fs::path name(next());
            check(name==name.filename() && name.extension()==".aypreset",
                  "choose a single .aypreset filename without a directory");
            if(flag=="--load-preset" || flag=="--load-factory"){
                check(out.loadNames[effect].empty(),"choose only one preset per module");
                out.loadNames[effect]=name;out.factory[effect]=flag=="--load-factory";
            }else{
                check(out.saveName.empty(),"save one module at a time");
                out.saveName=name;out.saveInsert=effect;out.withAudio=flag=="--save-with-audio";
            }
        }
        else if(flag=="--project")out.project=next();
        else if(flag=="--bank"){auto& key=insert()?out.insert_key:out.source_key;key=next();}
        else if(flag=="--insert-note"){
            const auto time=integer(next()),length=integer(next()),channel=integer(next());
            const auto key=integer(next()),velocity=integer(next());
            check(time<duration && length && length<duration-time && channel<16 &&
                  key<128 && velocity && velocity<128,"invalid insert note or release outside the cue");
            const auto id=nextInsertId++;
            out.insert.push_back({time,AY_ON,channel,id,0,float(key),float(velocity)/127.f,0});
            out.insert.push_back({time+length,AY_OFF,channel,id,0,float(key),0,0});
        }
        else if(flag=="--set" || flag=="--at"){
            const auto time=flag=="--at"?integer(next()):0;
            check(time<duration,"event is outside the cue");
            const auto fx=insert();const auto id=integer(next());const auto value=decimal(next());
            if(flag=="--set")out.values.push_back({fx,id,value});
            else (fx?out.insert:out.source).push_back(automate(time,id,value));
        } else throw std::invalid_argument("unknown option");
    }
    check(out.load.empty() || (out.source_key.empty() && out.insert_key.empty()),
          "a saved patch already declares its bank keys");
    check(out.load.empty() || (out.loadNames[0].empty() && out.loadNames[1].empty()),
          "choose either pair recall or individual presets");
    check(out.save.empty() || out.saveName.empty(),"save either the pair or one module");
    return out;
}
void fresh(const fs::path& path) {
    check(!path.empty() && !fs::exists(path) && !fs::is_symlink(path) &&
          fs::is_directory(fs::absolute(path).parent_path()),"choose new output files in an existing folder");
}
// Two bars at 120 BPM. Only note messages, so a custom sampler can play too.
Events phrase() {
    constexpr uint8_t tune[]{62,69,72,76,74,69,65,67,62,69,72,74,77,76,72,69};
    Notes notes;
    for(uint32_t i=0;i<16;++i){
        const auto start=i*2*step;
        if(i%4==0)notes.midi(start,0x91,i==8?43:50,78);
        notes.midi(start,0x90,tune[i],i%4?99:120);
        notes.midi(start+step+2500,0x80,tune[i],0);
        if(i%4==3)notes.midi(start+step+3000,0x81,i==11?43:50,0);
    }
    notes.events.push_back(panic(duration-1));
    return std::move(notes.events);
}
void write_patch(const fs::path& path,std::span<const uint8_t> bytes) {
    fresh(path);std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    out.close();check(bool(out),"preset write failed");
}
// This host chooses the playback format from a trusted processor, not
// a path, file name or the preset itself. The processor must still bind it.
std::string_view mediaKind(std::string_view id){
    if(id=="org.ayaori.ivory-cart")return "sf2";
    if(id=="org.ayaori.noref")return "nrb";
    if(id=="org.ayaori.kinu")return "kinu";
    return "bank";
}
bool canTravel(std::string_view kind){return kind=="nrb" || kind=="kinu";}

// Only derive one existing read-only leaf below the already approved package.
// No scan, fallback to user folders or ability to write into the package.
fs::path factoryFile(const fs::path& package,Kind kind,const fs::path& verifiedLeaf){
    const auto folder=package/(kind==Kind::Presets?"Presets":"media");
    const auto file=folder/verifiedLeaf.filename();
    check(!fs::is_symlink(folder) && fs::is_directory(folder) &&
          !fs::is_symlink(file) && fs::is_regular_file(file) && fs::canonical(file)==file,
          "factory file unavailable or unsafe");
    return file;
}
void render(int argc,char** argv) {
    auto opt=options(argc,argv);
    fs::path dest=argv[6];fresh(dest);
    if(!opt.save.empty()){
        fresh(opt.save);
        check(fs::weakly_canonical(opt.save)!=fs::weakly_canonical(dest),"use distinct preset and WAV files");
    }
    Module source({argv[2],argv[3]}),insert({argv[4],argv[5]});
    Instance synth(source,rate),fx(insert,rate);
    check(source.api().role==AY_INSTRUMENT_V2 && insert.api().role==AY_EFFECT_V2,"expected instrument then effect");
    auto st=Pair{{source.metadata().id,opt.source_key,{}},{insert.metadata().id,opt.insert_key,{}}};
    if(!opt.load.empty())st=decode(ay::readBounded(opt.load,AY_MAX_STATE*2+512));
    check(st.source.id==source.metadata().id && st.insert.id==insert.metadata().id,"patch is for other modules");
    std::array<BankPtr,2> active;
    auto bind=[&](bool effect,BankPtr prepared){
        check((effect?fx:synth).bind(prepared),"module rejected the bank");
        active[effect]=std::move(prepared);
    };
    if(!st.source.bank.empty()||!st.insert.bank.empty()) {
        check(!opt.project.empty(),"choose the project containing this patch's media");
        MediaStore media(opt.project);
        if(!st.source.bank.empty())bind(false,media.open(st.source.bank).get());
        if(!st.insert.bank.empty())bind(true,media.open(st.insert.bank).get());
    }
    if(!opt.load.empty())check(synth.load(st.source.state) && fx.load(st.insert.state),"patch rejected");
    // Media type is a host profile, never inferred from an untrusted preset.
    // Unknown processors can still use a generic opaque bank.
    auto binding=[&](bool effect){
        const auto& patch=effect?st.insert:st.source;
        if(patch.bank.empty())return ayaori::preset::Media{};
        return ayaori::preset::Media{std::string(mediaKind(patch.id)),patch.bank};
    };
    // The host (not the plug-in or the state blob) supplies identity and location.
    auto location=[&](bool effect){
        return Location::external(argv[effect?4:2],effect?insert.metadata().id:source.metadata().id);
    };
    for(bool effect:{false,true})if(!opt.loadNames[effect].empty()){
        const auto place=location(effect);
        const auto selectFile=[&](Kind kind,const fs::path& leaf){
            const auto file=place.file(kind,leaf);
            if(opt.factory[effect])return factoryFile(argv[effect?4:2],kind,file);
            if(kind==Kind::Media){
                // A user patch derived from a factory sound need not copy
                // its bank. Only actual absence permits this exact lookup:
                // links, damaged content and unsafe folders remain errors.
                const bool missingFolder=fs::symlink_status(file.parent_path()).type()==fs::file_type::not_found;
                check(missingFolder || place.present(kind),"unsafe user media folder");
                if(missingFolder || fs::symlink_status(file).type()==fs::file_type::not_found)
                    return factoryFile(argv[effect?4:2],kind,file);
            }
            check(place.present(kind),"preset or media folder unavailable; relink the original bank");
            return file;
        };
        const auto file=selectFile(Kind::Presets,opt.loadNames[effect]);
        const auto data=ay::readBounded(file,ayaori::preset::max_bytes);
        auto& target=effect?st.insert:st.source;
        const auto required=ayaori::preset::required_media(data,target.id);
        if(!required.kind.empty() && target.bank.empty()){
            check(required.kind==mediaKind(target.id) && canTravel(required.kind),
                  "select the exact playback bank using --project and --bank");
            check(opt.save.empty(),"bind project media explicitly before saving a pair");
            const auto bank=Bank::read(selectFile(Kind::Media,required.sha256+".bin"));
            check(bank->key()==required.sha256,"portable bank content changed");
            bind(effect,bank);
            target.bank=bank->key();
        }
        const auto patch=ayaori::preset::decode(data,target.id,binding(effect));
        check((effect?fx:synth).load(patch.state),"module rejected the preset");
        std::cout<<"Loaded: "<<utf8(file)<<'\n';
    }
    for(auto edit:opt.values)check((edit.insert?fx:synth).set(edit.id,edit.value),"invalid setting");
    if(!opt.save.empty()){st.source.state=synth.save();st.insert.state=fx.save();}
    State preset;
    if(!opt.saveName.empty()) {
        auto place=location(opt.saveInsert);
        const auto file=place.file(Kind::Presets,opt.saveName);
        place.checkBase();
        check(!fs::exists(file) && !fs::is_symlink(file),"choose a new preset name");
        if(opt.withAudio)
            check(active[opt.saveInsert] && canTravel(binding(opt.saveInsert).kind),
                  "Save with audio needs a validated Kinu or NoRef playback bank");
        check(file.lexically_normal()!=fs::absolute(dest).lexically_normal(),"use distinct preset and WAV files");
        const auto& target=opt.saveInsert?st.insert:st.source;
        preset=ayaori::preset::encode(target.id,(opt.saveInsert?fx:synth).save(),binding(opt.saveInsert));
    }
    auto notes=(source.api().flags&AY_MIDI_V2)?phrase():Events{};
    notes.insert(notes.end(),opt.source.begin(),opt.source.end());
    Chain chain(synth,fx,std::move(notes),std::move(opt.insert));
    std::vector<float> audio(2*duration);
    for(uint32_t start=0;start<duration;start+=128)
        check(chain.render(audio.data()+2*start,std::min(128u,duration-start))==AY_OK,"process failed");
    float peak=0;for(auto v:audio)peak=std::max(peak,std::abs(v));
    if(!preset.empty()) {
        const auto place=location(opt.saveInsert);
        if(opt.withAudio){
            const auto& bank=active[opt.saveInsert];
            MediaStore portable(place.prepareMediaRoot());
            portable.persist(bank).get();
            std::cout<<"Audio: "<<utf8(place.file(Kind::Media,bank->key()+".bin"))<<'\n';
        }
        auto path=place.saveNew(Kind::Presets,opt.saveName,preset);
        std::cout<<"Saved: "<<utf8(path)<<'\n';
    }
    ay::wav(dest,audio,rate);
    if(!opt.save.empty())write_patch(opt.save,encode(st));
    std::cout<<source.api().name<<" -> "<<insert.api().name<<": "<<duration
             <<" stereo frames at "<<rate<<" Hz; peak "<<peak<<(peak==0?" (silent)":"")<<'\n';
}
}
int main(int argc,char** argv) try {
    using namespace ayaori::sdk;
    std::string_view command=argc>1?argv[1]:"";
    if(command=="list" && argc==3){
        for(const auto& item:catalog(argv[2]))
            std::cout<<reason(item.status)<<'\t'<<item.meta.id<<'\t'<<item.meta.version<<'\t'
                     <<item.meta.role<<'\t'<<item.meta.name<<'\t'<<item.meta.vendor<<'\n';
    } else if(command=="paths" && argc==3){
        const auto item=inspect(argv[2]);
        check(item.status==Status::ok,"select an available ABI 2 package");
        const auto place=Location::external(item.package,item.meta.id);
        std::cout<<"Presets: "<<utf8(place.directory())<<"\nFiles: "<<utf8(place.directory(Kind::Files))<<'\n';
    } else if(command=="probe" && argc==4){
        Module module({argv[2],argv[3]});Instance device(module,rate);
        const auto& api=module.api();
        std::cout<<api.id<<" "<<api.version<<" "<<api.inputs<<" -> "<<api.outputs
                 <<" media="<<bool(api.flags&AY_MEDIA_V2)<<" MIDI="<<bool(api.flags&AY_MIDI_V2)<<'\n';
        // Capabilities of this approved processor only. Never open an editor
        // or read its asset for a probe, scan or render.
        if(const auto* keys=module.keys())
            std::cout<<"Command MIDI: "<<keys->first<<".."<<keys->last<<'\n';
        if(const auto* meter=module.telemetry())
            std::cout<<"Telemetry bytes: "<<meter->bytes<<'\n';
        for(uint32_t i=0;i<api.parameter_count;i++) {
            const auto& p=api.parameters[i];
            std::cout<<p.id<<' '<<p.name<<" = "<<device.get(p.id)<<" ["<<p.minimum<<", "<<p.maximum<<"]"
                     <<((p.flags&AY_AUTOMATE)?" auto":"")<<'\n';
        }
    } else if(command=="render" && argc>=7)render(argc,argv);
    else if(command=="import" && argc==4){
        MediaStore store(argv[2]);std::cout<<store.import_file(argv[3]).get()->key()<<'\n';
    } else {std::cout<<usage;return command=="--help"?0:2;}
    return 0;
} catch(const std::exception& e){std::cerr<<"ayplug: "<<e.what()<<'\n';return 1;}
