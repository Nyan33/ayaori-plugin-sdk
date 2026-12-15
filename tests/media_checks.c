/* SPDX-License-Identifier: GPL-3.0-only */
#include "aycheck_editor_media_v1.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);return 1;} } while(0)

int main(void) {
    AyMediaHeaderV1 h={UINT64_MAX,42,AY_MEDIA_READY,65535,"\xe9\x9f\xb3\xf0\x9f\x8e\xb5.sf2"};
    AyMediaRowV1 r={16383,127,"Rack A/B"};
    const char* bad[]={"bad\nname","\xc1\xbf","\xe0\x82\x80","\xf0\x82\x80\x80",
        "\xed\xa0\x80","\xf4\x90\x80\x80","\xf0\x9f\x8e", "\xc2\x80","\xe2\x80\xae"};
    const char* path[]={"../secrets","/root","..\\bad","D:samples","C:\\Banks\\a"};
    size_t i;
    CHECK(!ay_valid_media_service_v1(NULL));
    CHECK(!ay_valid_media_header_v1(NULL) && !ay_valid_media_row_v1(NULL));
    CHECK(ay_valid_media_header_v1(&h) && ay_valid_media_row_v1(&r));
    CHECK(ay_valid_media_page_v1(&h,h.instance,42,65407,128));
    CHECK(ay_valid_media_page_v1(&h,h.instance,42,65534,1));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,42,65535,1));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,42,65534,2));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,42,0,0));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,42,0,129));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,42,UINT32_MAX,2));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,42,1,UINT32_MAX));
    CHECK(!ay_valid_media_page_v1(&h,0,42,0,1));
    CHECK(!ay_valid_media_page_v1(&h,h.instance,41,0,1));
    CHECK(!ay_valid_media_page_v1(NULL,h.instance,42,0,1));
    CHECK(ay_valid_media_audition_v1(&h,h.instance,42,0,0,0,0));
    CHECK(ay_valid_media_audition_v1(&h,h.instance,42,16383,127,127,1));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,0,0,NAN));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,0,0,INFINITY));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,0,0,-0.01f));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,0,0,1.01f));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,16384,0,0,1));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,128,0,1));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,0,128,1));
    h.count=65536;CHECK(!ay_valid_media_header_v1(&h));
    h.count=0;CHECK(!ay_valid_media_header_v1(&h));
    h.status=AY_MEDIA_EMPTY;CHECK(ay_valid_media_header_v1(&h));
    h.status=AY_MEDIA_MISSING;CHECK(ay_valid_media_header_v1(&h));
    CHECK(!ay_valid_media_audition_v1(&h,h.instance,42,0,0,0,1));
    h.count=1;CHECK(!ay_valid_media_header_v1(&h));
    h.count=0;h.status=3;CHECK(!ay_valid_media_header_v1(&h));
    h.status=AY_MEDIA_EMPTY;h.instance=0;CHECK(!ay_valid_media_header_v1(&h));
    h.instance=42;h.revision=0;CHECK(!ay_valid_media_header_v1(&h));
    h.revision=1;
    for(i=0;i<sizeof(path)/sizeof(*path);++i){
        memcpy(h.label,path[i],strlen(path[i])+1);
        CHECK(!ay_valid_media_header_v1(&h));
    }
    memset(h.label,'A',sizeof(h.label));
    CHECK(!ay_valid_media_header_v1(&h));
    h.label[sizeof(h.label)-1]='\0';
    CHECK(ay_valid_media_header_v1(&h));
    r.bank=16384;CHECK(!ay_valid_media_row_v1(&r));
    r.bank=1;r.program=128;CHECK(!ay_valid_media_row_v1(&r));
    r.program=0;
    for(i=0;i<sizeof(bad)/sizeof(*bad);++i){
        memcpy(r.name,bad[i],strlen(bad[i])+1);
        CHECK(!ay_valid_media_row_v1(&r));
    }
    memset(r.name,'z',sizeof(r.name));
    r.name[sizeof(r.name)-1]=(char)0xf1;
    CHECK(!ay_valid_media_row_v1(&r));
    puts("Media v1: bounds, revisions, UTF-8, addresses and preview ranges OK");
    return 0;
}
