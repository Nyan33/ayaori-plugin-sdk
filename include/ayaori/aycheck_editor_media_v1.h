/* SPDX-License-Identifier: GPL-3.0-only
 * Optional UI-thread checks; neither authentication nor a memory sandbox.
 * Use only with live objects supplied by already approved components. */
#ifndef AYAORI_AYCHECK_EDITOR_MEDIA_V1_H
#define AYAORI_AYCHECK_EDITOR_MEDIA_V1_H
#include "ay_editor_media_v1.h"
#include <stddef.h>

static inline int ay_valid_media_service_v1(const AyEditorMediaV1* m) {
    return m && m->abi==AY_EDITOR_MEDIA_ABI_V1 && m->size>=sizeof(*m) &&
           m->header && m->rows && m->choose && m->audition;
}

/* Validate within the fixed capacity; reject truncated sequences, overlong
 * encodings, controls and directional overrides. Only labels must be leaves. */
static inline int ay_valid_media_text_v1(const char* bytes, size_t capacity, int label) {
    const unsigned char* text=(const unsigned char*)bytes;
    size_t i=0;
    if(!text)return 0;
    while(i<capacity){
        unsigned int c=text[i++],extra,min;
        if(!c)return 1;
        if(c<128){
            if(c<32 || c==127 || (label && (c=='/' || c=='\\' || (i==2 && c==':'))))return 0;
            continue;
        }
        if(c>=194 && c<=223){extra=1;min=128;c&=31;}
        else if(c>=224 && c<=239){extra=2;min=2048;c&=15;}
        else if(c>=240 && c<=244){extra=3;min=65536;c&=7;}
        else return 0;
        if(extra>capacity-i)return 0;
        while(extra){
            unsigned int next=text[i++];
            if((next&192)!=128)return 0;
            c=(c<<6)|(next&63);
            --extra;
        }
        if(c<min || c<=159 || (c>=0xd800 && c<=0xdfff) || c>0x10ffff ||
           (c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069))return 0;
    }
    return 0;
}

static inline int ay_valid_media_header_v1(const AyMediaHeaderV1* h) {
    return h && h->instance && h->revision && h->status<=AY_MEDIA_MISSING &&
           h->count<=AY_EDITOR_MEDIA_LIMIT_V1 && ((h->status==AY_MEDIA_READY)==(h->count!=0)) &&
           ay_valid_media_text_v1(h->label,sizeof(h->label),1);
}

static inline int ay_valid_media_row_v1(const AyMediaRowV1* row) {
    return row && row->bank<=16383 && row->program<=127 &&
           ay_valid_media_text_v1(row->name,sizeof(row->name),0);
}

/* current must be the host's validated snapshot, not one supplied by a panel. */
static inline int ay_media_matches_v1(const AyMediaHeaderV1* current, uint64_t owner, uint64_t rev) {
    return current && owner && rev && current->instance==owner && current->revision==rev;
}

static inline int ay_valid_media_page_v1(const AyMediaHeaderV1* current, uint64_t owner, uint64_t rev,
                                         uint32_t first, uint32_t length) {
    return ay_media_matches_v1(current,owner,rev) && current->status==AY_MEDIA_READY &&
           length && length<=AY_EDITOR_MEDIA_PAGE_V1 && first<current->count &&
           length<=current->count-first;
}

/* The host must additionally check the address exists in this generation
 * and that a release belongs to the calling editor's active preview. */
static inline int ay_valid_media_audition_v1(const AyMediaHeaderV1* current, uint64_t owner,
                                             uint64_t rev, uint32_t bank, uint32_t program,
                                             uint32_t note, float velocity) {
    return ay_media_matches_v1(current,owner,rev) && current->status==AY_MEDIA_READY &&
           bank<=16383 && program<=127 && note<=127 && velocity>=0 && velocity<=1;
}
#endif
