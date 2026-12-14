// SPDX-License-Identifier: GPL-3.0-only
#include "check.hpp"

using namespace tests;

int main(int argc,char** argv) try {
    check(argc==4,"pass ToneLamp, Trim and Bank");
    Module lamp(trusted(argv[1])),trim(trusted(argv[2])),bank(trusted(argv[3]));
    check(!bank.keys() && !bank.telemetry(),"malformed capability accepted");
    auto* k=lamp.keys();
    check(k && k->first==24 && k->last==25,"silent range");
    check(lamp.telemetry() && lamp.telemetry()->bytes==2,"meter");
    Instance source(lamp,48000),fx(trim,48000);
    auto before=source.save();
    Notes n;
    n.midi(0,0x90,25,100);
    n.midi(26,0x80,25,0);
    n.midi(28,0x90,69,100); // entered first, but commands precede attacks
    n.midi(28,0x91,25,100);
    n.midi(28,0x91,24,100);
    n.midi(28,0x91,67,100);
    n.midi(320,0x81,67,0);
    n.events.push_back(panic(350));
    Schedule sorted(source.api(),n.events,k);
    float audio[AY_MAX_BLOCK*2]{};
    AyBlockV2 block{sizeof(block),64,0,nullptr,audio,nullptr,0,0};
    sorted.pull(block);
    check(block.count==6 && block.events[2].value==24 && block.events[3].value==25 &&
          block.events[4].value==69 && block.events[5].value==67,"unstable command order");
    Chain chain(source,fx,n.events);
    uint8_t bytes[3]={5,6,7};
    auto meter=[&](int bright,int playing){
        check(source.capture(bytes)==2 && bytes[0]==bright && bytes[1]==playing &&
              bytes[2]==7,"snapshot incomplete, stale or oversized");
    };
    check(chain.render(audio,28)==AY_OK,"command block");
    check(source.capture(std::span(bytes).first(1))==0 && bytes[0]==5,"short buffer modified");
    check(std::all_of(audio,audio+56,[](float s){return s==0;}),"command generated sound");
    meter(1,0);
    check(chain.render(audio,256)==AY_OK && audio[2]!=0,"missing note");
    meter(1,1);
    check(chain.render(audio,48)==AY_OK,"release");
    meter(1,0);
    check(chain.render(audio,32)==AY_OK,"panic");
    meter(0,0);
    check(before==source.save(),"live activity leaked into the preset");
    chain.restart();
    auto bright=render(chain,384,{37,11});
    chain.restart();
    check(render(chain,384,{256})==bright,"snapshot or partition changed the sound");
    n.events.erase(std::remove_if(n.events.begin(),n.events.end(),
        [](const AyEvent& e){return e.kind==AY_ON && e.value==25;}),n.events.end());
    Chain other(source,fx,std::move(n.events));
    other.restart();
    check(render(other,384)!=bright,"silent command did not change tone");
    std::cout<<"Command notes, meter, reset, precedence, block splits and malformed extensions OK\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
