// Sunbird native ABI v1. Windows x64.
// No CRT, network, external process or settings writes.
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long usize;
typedef void (*Reply)(void *, const char *, usize);
typedef int (*Hook)(usize, void *, void *, void **);
typedef struct {
    u32 version;
    usize context;
    void (*log)(usize, u32, const char *, usize);
    Hook hook;
    int (*unhook)(usize, void *);
    int (*query)(usize,const char *,usize,Reply,void *);
    int (*observe_draw)(usize,void *);
    void (*redraw)(usize);
} Sunbird;
#define IMPORT __declspec(dllimport)
#define EXPORT __declspec(dllexport)
IMPORT u8 *GetModuleHandleW(const unsigned short *);
IMPORT u32 GetCurrentThreadId(void);
IMPORT usize GetTickCount64(void);
IMPORT void AcquireSRWLockExclusive(void **);
IMPORT void ReleaseSRWLockExclusive(void **);
IMPORT int PlaySoundW(const unsigned short *,void *,u32);
int _fltused = 0;
#define LOAD(p) __atomic_load_n(&(p), __ATOMIC_ACQUIRE)
#define STORE(p,v) __atomic_store_n(&(p),(v), __ATOMIC_RELEASE)
static usize context;
static Hook install;
static void (*redraw)(usize);

// Find code by its instructions instead of a fixed address, so a Phoenix
// update that only moves functions keeps working. "?" skips relocated bytes
// (call targets and RIP offsets). Structure offsets stay in the signature: a
// layout change must fail here, before any hook is installed.
// ">" marks the rarest four fixed bytes, which the scan looks for first.
typedef struct { const char *code; u8 *at; } Site;
typedef struct { u8 byte[256], fixed[256]; u32 len, anchor, found; } Signature;
#define COUNT(xs) (sizeof(xs)/sizeof((xs)[0]))
#define SITES 24
static u32 word(const u8 *p) {
    return p[0] | (u32)p[1]<<8 | (u32)p[2]<<16 | (u32)p[3]<<24;
}
static u32 nibble(char c) { return (u32)(c<='9' ? c-'0' : c-'a'+10); }
static void parseCode(Signature *s,const char *code) {
    s->len=s->anchor=s->found=0;
    while (*code && s->len<sizeof(s->byte)) {
        if (*code==' ') { code++; continue; }
        if (*code=='>') { s->anchor=s->len; code++; continue; }
        s->fixed[s->len]=*code!='?';
        s->byte[s->len]=0;
        if (*code=='?') code++;
        else { s->byte[s->len]=(u8)(nibble(code[0])<<4 | nibble(code[1])); code+=2; }
        s->len++;
    }
}
static int sameCode(const u8 *at,const Signature *s) {
    for (u32 i=0;i<s->len;i++) if (s->fixed[i] && at[i]!=s->byte[i]) return 0;
    return 1;
}
// Every signature must match exactly once in the executable sections.
static int locate(u8 *base,Site *sites,u32 count) {
    static Signature signs[SITES];
    static u8 first[65536];
    if (!base || base[0]!='M' || base[1]!='Z' || count>SITES) return 0;
    const u8 *pe=base+word(base+60);
    if (word(pe)!=0x4550 || (word(pe+4)&0xffff)!=0x8664 || (word(pe+24)&0xffff)!=0x20b) return 0;
    for (u32 i=0;i<sizeof(first);i++) first[i]=0;
    for (u32 i=0;i<count;i++) {
        parseCode(&signs[i],sites[i].code);
        first[word(signs[i].byte+signs[i].anchor)&0xffff]=1;
        sites[i].at=0;
    }
    u32 size=word(pe+80), sections=word(pe+6)&0xffff;
    const u8 *section=pe+24+(word(pe+20)&0xffff);
    for (;sections--;section+=40) {
        u32 length=word(section+8), start=word(section+12);
        if (!(word(section+36)&0x20000000)) continue; // Not executable.
        if (start>=size || length>size-start) return 0;
        u8 *code=base+start;
        for (u32 i=0;i+4<=length;i++) {
            if (!first[*(const unsigned short *)(code+i)]) continue;
            u32 value=word(code+i);
            for (u32 k=0;k<count;k++) {
                Signature *s=&signs[k];
                if (value!=word(s->byte+s->anchor) || i<s->anchor ||
                    s->len>length-(i-s->anchor)) continue;
                u8 *at=code+i-s->anchor;
                if (!sameCode(at,s)) continue;
                sites[k].at=at;
                s->found++;
            }
        }
    }
    for (u32 i=0;i<count;i++) if (signs[i].found!=1) return 0;
    return 1;
}
static int isCode(const u8 *at,const char *code) {
    static Signature s;
    parseCode(&s,code);
    return at && sameCode(at,&s);
}
// Destination of a direct call, or 0 if there is no call at this address.
static u8 *callee(u8 *at) {
    return *at==0xe8 ? at+5+(int)word(at+1) : 0;
}
enum { PROFILE_VIEW, PROFILE_DROP, ROW_CALLER, VOICE_ROW, NAME_LEAF, OPEN_PROFILE, OPEN_TILE, VOICE_CARD,
    CARD_CALLER, SVG_NEW, SVG_PATH, SVG_INTO_ANY, DIV_STYLE, PUSH_ANY,
    LIST_ROW, LIST_NAME, LIST_ICON, ICON_PATH };
static Site desktop[]={
    // Profile identity: reads the user id at PROFILE_ID.
    [PROFILE_VIEW]={"55 41 57 41 56 41 55 41 54 56 57 >53 b8 48 1a 00 00 e8 ? ? ? ? 48 29 c4 48 8d ac 24 80 00 00 "
     "00 0f 29 bd b0 19 00 00 0f 29 b5 a0 19 00 00 48 c7 85 98 19 00 00 fe ff ff ff 4d 89 cc 4c 89 "
     "c3 48 89 d7 48 89 8d 28 15 00 00 48 8b 85 30 1a 00 00 44 8a ba 71 2c 00 00 4c 8b 28 48 89 d1 "
     "4c 89 ea e8 ? ? ? ? 88 85 8c 19 00 00 83 bf 68 1c 00 00 ff 74 0a 8a 87 e5 1f 00 00 34 01 eb "
     "02 b0 01 0f b6 c0 31 c9 80 bd 8c 19 00 00 00 0f 45 c8 89 8d b8 18 00 00 48 8d 93 d8 07 00 00 "
     "4c 8d 05 ? ? ? ? 48 8d b5 b0 0c 00 00 48 89 f1 e8 ? ? ? ? b9 a0 3a 00 00 48 03 0e 4c 8d b7 "
     "60 26 00 00 4c 89 f2 e8 ? ? ? ? 90 4c 89 a5 a8 17 00 00",0},
    // drop_in_place for the same profile view.
    [PROFILE_DROP]={"55 48 83 ec 30 48 8d 6c 24 30 48 c7 45 f8 fe ff ff ff 48 >8b 81 28 25 00 00 48 ff 08 48 89 "
     "4d f0 75 11 48 8b 45 f0 48 8d 88 28 25 00 00 e8 ? ? ? ? 90 48 8b 45 f0 48 8d 88 68 26 00 00 "
     "e8 ? ? ? ? 90 48 8b 45 f0 48 8d 88 f0 24 00 00 e8 ? ? ? ? 90 48 8b 45 f0 48 8d 88 f8 26 00 "
     "00",0},
    // Caller passing the owned display name to the voice row.
    [ROW_CALLER]={"88 44 24 >30 44 88 7c 24 28 48 8d 85 90 02 00 00 48 89 44 24 20 48 8d 8d 70 02 00 00 48 8b "
     "95 58 02 00 00 4c 8b 85 60 02 00 00 4d 89 e9 e8 ? ? ? ? 90 c6 85 cf 02 00 00 00 48 8d 4d d8 "
     "e8 ? ? ? ?",0},
    // voice-user-name builder.
    [VOICE_ROW]={"55 41 57 41 56 41 54 56 57 53 48 >81 ec 70 0a 00 00 48 8d ac 24 80 00 00 00 48 c7 85 e8 09 "
     "00 00 fe ff ff ff 4d 89 ce 4d 89 c7 48 89 d7 48 89 ce 48 8b 9d 78 0a 00 00 c6 85 d1 09 00 00 "
     "01 48 89 d9 e8 ? ? ? ? 90 4c 8b a5 70 0a 00 00 48 8b 48 10 48 8b 40 18 48 85 c9 74 0f 83 f9 "
     "01 75 06 48 83 c0 70 eb 04",0},
    // Where that builder appends the name to its container.
    [NAME_LEAF]={"48 8d 8d 60 03 00 00 48 8d 95 c8 08 00 00 49 89 f8 e8 ? ? ? ? >90 8a 85 58 0a 00 00 4c 8d 85 "
     "08 06 00 00 41 88 00 8a 85 d2 09 00 00 88 85 e3 09 00 00 b0 01 88 85 e2 09 00 00 88 85 e1 09 "
     "00 00 88 9d e0 09 00 00 48 8d 8d d0 02 00 00 48 8d 95 60 03 00 00",0},
    // Every profile popout is opened here, from chat, member lists and voice.
    [OPEN_PROFILE]={"55 41 57 41 56 56 57 53 48 81 ec 98 02 00 00 48 8d ac 24 80 00 00 00 48 c7 85 10 02 00 00 fe "
     "ff ff ff 4c 89 cf 4c 89 c6 48 89 cb 48 89 95 00 02 00 00 48 8d >82 18 01 00 00 48 8d 0d ? ? "
     "? ? 4c 8d 85 80 00 00 00 49 89 08 48 8d 0d ? ? ? ? 49 89 48 08 49 89 40 10 48 8d 05 ? ? ? ? "
     "49 89 40 18 c6 85 0f 02 00 00 01 48 8d 15 ? ? ? ? 48 8d 4d b0 e8 ? ? ? ? 90 0f 10 45 b0 0f "
     "29 85 c0 01 00 00 4c 8b 45 c0 4c 89 85 d0 01 00 00 48 8b 95 c8 01 00 00 48 8d 8d 80 00 00 00 "
     "e8 ? ? ? ? 90 48 8b 85 90 00 00 00 48 89 85 f0 01 00 00 0f 10 85 80 00 00 00 0f 29 85 e0 01 "
     "00 00 c6 85 0f 02 00 00 01 48 8d 8d c0 01 00 00 e8 ? ? ? ?",0},
    // Its wrapper for the people shown in the call view. Nothing else calls it.
    [OPEN_TILE]={"41 57 41 56 41 54 56 57 53 48 81 ec 58 01 00 00 0f 29 bc 24 40 01 00 00 0f 29 b4 24 30 01 00 "
     "00 4c 89 ce 4c 89 c7 48 89 d3 49 89 ce 0f 28 b4 24 b0 01 00 00 4c 8b >a4 24 c0 01 00 00 0f "
     "28 bc 24 d0 01 00 00 48 8b 94 24 c8 01 00 00 4c 8d 7c 24 70 41 b8 c0 00 00 00 4c 89 f9 e8 ? "
     "? ? ? 0f 11 7c 24 60 4c 89 7c 24 58 31 c0 48 89 44 24 50 4c 89 64 24 40 48 89 44 24 30 0f 11 "
     "74 24 20 48 c7 44 24 48 08 00 00 00 4c 89 f1 48 89 da 49 89 f8 49 89 f1 e8 ? ? ? ? 0f 28 b4 "
     "24 30 01 00 00 0f 28 bc 24 40 01 00",0},
    // Voice-card popover builder.
    [VOICE_CARD]={"55 41 57 41 56 41 54 56 57 53 48 81 ec 10 06 00 00 48 8d ac 24 80 00 00 00 48 c7 85 88 05 00 "
     "00 fe ff ff ff >44 89 c8 49 89 d6 48 89 cb 4c 8b 8d f8 05 00 00 48 8d 8d 68 05 00 00 48 89 "
     "11 48 89 4c 24 20 48 8d b5 60 03 00 00 48 89 f1 44 89 c2 41 89 c0 e8 ? ? ? ? 48 8b 0e 48 83 "
     "f9 02 0f 84 ? ? ? ? 4c 8b 85 68 03 00 00",0},
    // Voice-row caller of the popover builder.
    [CARD_CALLER]={">8b 9a 60 16 00 00 44 8b b2 64 16 00 00 c6 85 2c 06 00 00 01 4c 89 f9 e8 ? ? ? ? 90 49 8b 0f "
     "c6 85 2c 06 00 00 01 48 89 4c 24 28 48 89 44 24 20 48 8d 8d 00 06 00 00 48 89 fa 41 89 d8 45 "
     "89 f1 e8 ? ? ? ? 90 48 8d 9d 50 02 00 00 41 b8 88 00 00 00 48 89 d9 48 8b 95 20 06 00 00",0},
    // GPUI's own SVG and Div builders.
    [SVG_NEW]={"56 48 83 ec 20 48 89 ce e8 ? ? ? ? >c7 86 00 05 00 00 ff ff ff ff c6 86 50 05 00 00 ff c6 86 "
     "68 05 00 00 ff 48 c7 86 98 05 00 00 00 00 00 00 c6 86 80 05 00 00 ff 48 89 f0 48 83 c4 20 5e "
     "c3",0},
    // Svg::path can already be hooked by Sunbird, so this starts past its entry.
    [SVG_PATH]={"90 48 8b 45 c8 48 89 45 e0 0f 10 45 b8 0f 29 45 d0 48 8b 45 f8 48 8d 88 50 05 00 00 48 89 4d "
     "f0 0f >b6 80 50 05 00 00 3c ff 74 26 3c 19 72 22 48 8b 45 f8 48 8b 80 58 05 00 00 f0 48 ff "
     "08 75 11 48 8b 45 f8 48 8d 88 58 05 00 00 e8 ? ? ? ? 90 48 8b 45 e0 48 8b 4d f0 48 89 41 10 "
     "0f 28 45 d0 0f 11 01 41 b8 a8 05 00 00 48 89 f1 48 8b 55 f8 e8 ? ? ? ? 48 89 f0 48 83 c4 78 "
     "5e 5d c3",0},
    // Svg::flex_none, then Svg::into_any_element right after it.
    [SVG_INTO_ANY]={"56 48 83 ec 20 48 89 ce 48 8b 82 48 04 00 00 0f 28 05 ? ? ? ? 0f 11 80 f0 00 00 00 b9 ff ff "
     "ff ff 48 89 88 38 02 00 00 41 b8 a8 05 00 00 48 89 f1 e8 ? ? ? ? 48 89 f0 48 83 c4 20 5e c3 "
     "56 57 48 81 ec c8 05 00 00 48 89 ce 48 8d 7c 24 >20 41 b8 a8 05 00 00 48 89 f9 e8 ? ? ? ? 48 "
     "89 f1 48 89 fa e8 ? ? ? ? 48 89 f0 48 81 c4 c8 05 00 00 5f 5e c3",0},
    // Style of a Div.
    [DIV_STYLE]={"48 83 ec 28 48 8b 01 48 85 c0 74 >06 80 78 10 00 74 10 48 8b 41 08 48 8b 80 48 04 00 00 48 "
     "83 c4 28 c3 48 8d 0d ? ? ? ? 4c 8d 05 ? ? ? ? ba 81 00 00 00 e8 ? ? ? ? 0f 0b",0},
    // Appends to a Div's children.
    [PUSH_ANY]={"55 41 56 56 57 53 48 81 ec 90 00 00 00 48 8d ac 24 80 00 00 00 48 c7 45 08 fe ff ff ff 48 89 "
     "d7 48 89 ce 0f 10 02 0f 10 4a 10 0f 29 45 e0 0f 29 4d f0 48 >8b 5d e0 31 c9 48 85 db 0f 95 "
     "c1 48 8b 46 40 ba 02 00 00 00 48 83 f8 03 72 07 48 89 c2",0},
    // Voice row of the newer channel list (mana_list), built from nodes instead
    // of Divs. Reads the user id at LIST_ID.
    [LIST_ROW]={"55 41 57 41 56 41 55 41 54 56 57 53 48 81 ec 88 05 00 00 48 8d ac 24 80 00 00 00 0f 29 bd f0 "
     "04 00 00 0f 29 b5 e0 04 00 00 48 c7 85 d8 04 00 00 fe ff ff ff 0f 28 f2 48 89 cb 48 8b >89 "
     "e0 00 00 00 48 89 8d 80 04 00 00 4c 8b b3 d8 00 00 00 4c 89 b5 38 04 00 00 8a 83 88 00 00 00 "
     "88 85 ab 04 00 00 44 8a 83 0f 01 00 00 44 88 85 af 04 00 00 c6 85 00 04 00 00 18 48 8d 05 ? "
     "? ? ? 48 89 85 08 04 00 00 48 c7 85 10 04 00 00 06 00 00 00 48 89 8d 60 04 00 00 48 89 8d f8 "
     "03 00 00 c6 85 f0 03 00 00 05 48 8b 02 48 89 95 40 04 00 00 4c 8b 62 08 48 83 f8 02 48 89 85 "
     "68 04 00 00 44 88",0},
    // Where that row appends the whole name, plain or styled.
    [LIST_NAME]={"90 48 8b >95 e0 03 00 00 31 c9 88 8d d7 04 00 00 88 8d d6 04 00 00 88 8d d5 04 00 00 88 8d "
     "d4 04 00 00 40 88 bd d3 04 00 00 40 88 bd d2 04 00 00 48 89 c1 e8 ? ? ? ? 90 48 8b 95 58 04 "
     "00 00",0},
    // Builds one of that row's status icons: (name, user id, icon, color, tooltip).
    [LIST_ICON]={"55 41 56 56 57 53 48 81 ec 80 00 00 00 48 8d ac 24 80 00 00 00 48 c7 45 f8 fe ff ff ff >66 "
     "44 89 ce 4c 89 c7 48 89 d3 49 89 ce c6 45 f7 01 e8 ? ? ? ? 90 c6 45 f7 01 48 89 c1 4c 89 f2 "
     "49 89 d8 49 89 f9 e8 ? ? ? ? 90 c6 45 f7 01 48 89 c1 e8 ? ? ? ? 90 c6 45 f7 01 48 89 c1 e8 ? "
     "? ? ? 90 c6 45 f7 01 48 8d 15 ? ? ? ? 41 b8 0f 00 00 00 48 89 c1 e8 ? ? ? ? 90 48 89 c7 48 "
     "89 45 c8 48 8b 55 58 80 3a 19 0f 84 ? ?",0},
    // Icon number to SVG path, then the lookup by name that knows their count.
    [ICON_PATH]={"0f b7 c1 48 8d 04 80 >c1 e0 04 48 8d 0d ? ? ? ? 48 8b 4c 08 10 48 8b 41 18 48 8b 51 20 c3 41 "
     "57 41 56 41 55 41 54 56 57 55 53 48 83 ec 28 48 89 d3 48 89 ce 4c 8d 05 ? ? ? ? 41 b9 04 00 "
     "00 00 e8 ? ? ? ? 48 8d 7b fc 84 c0 48 0f 44 fb 41 bf ? ? ? ?",0},
};
// Appends a child to a node, called at LIST_NAME.
static const char childNodeCode[]=
    "55 56 48 81 ec 88 00 00 00 48 8d ac 24 80 00 00 00 48 c7 45 00 fe ff ff ff 48 89 d6 48 8d 45 "
    "f0 48 89 08 48 8d 4d d0 48 89 41 f8 c7 01 00 00 00 00 48 89 51 08 c6 45 ff 01 48 89 c1 e8";
// Sets a node's icon, called by LIST_ICON.
static const char setIconCode[]=
    "55 56 48 81 ec 88 00 00 00 48 8d ac 24 80 00 00 00 48 c7 45 00 fe ff ff ff 48 89 d6 48 8d 45 "
    "f0 48 89 08 48 8d 4d d0 48 89 41 f8 c7 01 02 00 00 00 0f 10 02 0f 10 4a 0c 0f 11 41 04 0f 11 "
    "49 10 c6 45 ff 01 48 89 c1 e8 ? ? ? ? 90 48 8d 55 a8 c7 02 02 00 00 00 0f 10 06 0f 10 4e 0c "
    "0f 11 42 04 0f 11 4a 10";
// Sets a node's display to flex, called by LIST_ICON.
static const char setFlexCode[]=
    "55 48 83 ec 30 48 8d 6c 24 30 48 c7 45 f8 fe ff ff ff 48 8d 45 f0 48 89 08 48 89 c1 e8 ? ? ? ? "
    "90 c6 80 77 02 00 00 01 48 8b 45 f0 48 83 c4 30 5d c3";
// Div::child, called at NAME_LEAF. It appends through PUSH_ANY at parent+64.
static const char childCode[]=
    "55 56 48 83 ec 78 48 8d 6c 24 70 48 c7 45 00 fe ff ff ff 48 89 55 f8 48 89 ce 48 8d 4d b0 4c "
    "89 c2 e8 ? ? ? ? 90 0f 10 45 b0 0f 10 4d c0 0f 29 4d e0 0f 29 45 d0 48 8b 45 f8 48 8d 48 40 "
    "48 8d 55 d0 e8";
enum { MEDIA_DROP, MEDIA_VOLUME, MEDIA_DISCONNECT, MEDIA_CONNECT };
static Site media[]={
    // Connection drop.
    [MEDIA_DROP]={"55 56 48 83 ec 48 48 8d 6c 24 40 48 c7 45 00 fe ff ff ff 48 89 4d f8 e8 ? ? ? ? 90 48 8b 45 "
     "f8 >48 8b 88 10 01 00 00 48 8b 90 18 01 00 00 48 c7 80 10 01 00 00 00 00 00 00 48 85 c9 74 "
     "2a 48 89 4d e8 48 89 4d f0 48 83 c1 10 e8 ? ? ? ? 90 48 8b 45 f0 f0 48 ff 08 75 0a 48 8d 4d "
     "e8",0},
    // Set user volume.
    [MEDIA_VOLUME]={"56 57 53 48 83 >ec 20 0f 28 c3 4c 89 c6 48 89 d7 48 8b 99 a0 00 00 00 48 83 c3 10 e8 ? ? ? ? "
     "48 89 d9 48 89 fa 49 89 f0 0f 28 d8 48 83 c4 20 5b 5f 5e e9 ? ? ? ?",0},
    // Disconnect user.
    [MEDIA_DISCONNECT]={"41 57 41 56 56 57 53 48 83 ec >50 4c 89 c6 48 89 d7 48 89 cb 48 8b 89 a0 00 00 00 48 83 c1 "
     "10 e8 ? ? ? ? 48 c7 44 24 20 01 00 00 00 48 8d 4c 24 30 41 b9 01 00 00 00 48 89 f2 45 31 c0 "
     "e8 ? ? ? ? 4c 8b 74 24 38 83 7c 24 30 01 0f 84 ? ? ? ? 4c 8b 7c 24 40 48 85 f6 74 0e 4c 89 "
     "f9 48 89 fa 49 89 f0 e8 ? ? ? ? 4c 89 74 24 38",0},
    // Connect user.
    [MEDIA_CONNECT]={"55 41 57 41 56 41 55 41 54 56 57 53 48 81 ec d8 00 00 00 48 8d ac 24 80 00 00 00 >0f 29 75 "
     "40 48 c7 45 38 fe ff ff ff 45 89 cd 4c 89 c6 48 89 55 30 48 89 cb 4c 8b a1 a0 00 00 00 48 c7 "
     "44 24 20 01 00 00 00 48 8d 4d d0 41 b9 01 00 00 00 4c 89 c2 45 31 c0 e8 ? ? ? ? 4c 8b 7d d8 "
     "83 7d d0 01 0f 84 ? ? ? ? 4c 8b b5 c8 00 00 00",0},
};
// Layout fixed by the signatures above.
enum { PROFILE_ID=0x2660, OPEN_LABELS=0x108, OPEN_ID=0x118, LIST_ID=0xe0, NODE_DISPLAY=0x277, DISPLAY_NONE=3, SVG_SIZE=0x5a8, SVG_STYLE=0x448 };

// The in-process media interface accepts a borrowed decimal user id. The
// original setter copies it onto its queue. Only the live connection holding
// that id is eligible. Drop and all volume changes use the same lock.
typedef void (*Connect)(void *,const char *,usize,u32,const u32 *,usize,u8,float);
typedef void (*Disconnect)(void *,const char *,usize);
typedef void (*SetVolume)(void *,const char *,usize,float);
typedef void (*Drop)(void *);
static Connect connectOriginal;
static Disconnect disconnectOriginal;
static SetVolume volumeOriginal;
static Drop dropOriginal;
typedef struct {
    void *connection;
    usize id;
    char digits[20];
    u32 len;
    float base;
} Voice;
#define LIMIT 256
static Voice voices[LIMIT];
static int selected = -1, enabled;
static u32 percent = 20;
static void *guard;
static usize marker, shown, showAt, lastProfile, lastOwner, profileCount, closeCount, voiceClicks, voiceCards;
// Only retain the identity of the profile. It may have been destroyed by
// the time the plugin thread consumes the latest open/close transition.
static usize requested;
// A profile is shared by DMs, guild members and voice. Only accept a fresh
// voice-row gesture or a newly opened, voice-specific card for that user.
static usize armedUser, armedUntil, visibleVoiceCard;
#define ARM_MS 1500ULL
static void armVoice(usize id,usize now) {
    armedUser=id;
    armedUntil=id ? now+ARM_MS : 0;
}
static int takeVoice(usize id,usize now) {
    if (!armedUser || now>armedUntil) { armVoice(0,0); return 0; }
    if (id!=armedUser) return 0;
    armVoice(0,0);
    return 1;
}
static int changed;
// Discord can replace a profile's view just after opening it, before or after
// dropping the first one. During that time a new view of the same person takes
// over the focus instead of ending it. Views that were already open never do.
// A row that changes, or a full redraw, in the middle of the click makes Discord
// close the profile it is opening. Volumes change at once, the icon waits.
#define SETTLE_MS 500ULL
#define HANDOVER_MS 3000ULL
#define GRACE_MS 300ULL
#define VIEWS 16
typedef struct { usize owner; int focus; } View;
static View views[VIEWS];
static usize focusSince, endAt;
static View *viewOf(usize owner) {
    for (int i=0;i<VIEWS;i++) if (views[i].owner==owner) return &views[i];
    return 0;
}
static View *addView(usize owner) {
    View *v=viewOf(owner);
    for (int i=0;!v && i<VIEWS;i++) if (!views[i].owner) v=&views[i];
    for (int i=0;!v && i<VIEWS;i++) if (!views[i].focus) v=&views[i];
    if (v && v->owner!=owner) { v->owner=owner; v->focus=0; }
    return v;
}
static int focusViews(void) {
    int n=0;
    for (int i=0;i<VIEWS;i++) n+=views[i].owner && views[i].focus;
    return n;
}
static void requestFocus(usize owner,usize id) {
    for (int i=0;i<VIEWS;i++) views[i].focus=0;
    View *v=id ? addView(owner) : 0;
    if (v) v->focus=1;
    focusSince=GetTickCount64();
    endAt=0;
    requested=id;
    changed=1;
    STORE(marker,id);
    showAt=focusSince+SETTLE_MS;
}
static void redrawShown(usize before) {
    if (before!=LOAD(shown) && redraw) redraw(context);
}
static usize activeId(void) { return selected<0 ? 0 : voices[selected].id; }
static usize parse(const char *id,usize len) {
    if (!id || len<15 || len>20) return 0;
    usize n=0;
    for (usize i=0;i<len;i++) {
        u32 digit=(u32)(id[i]-'0');
        if (digit>9 || n>(~(usize)0-digit)/10) return 0;
        n=n*10+digit;
    }
    return n>=100000000000000ULL ? n : 0;
}
static int attenuate(int i,int target) {
    return target>=0 && i!=target && voices[i].connection==voices[target].connection;
}
static float level(int i) {
    return attenuate(i,selected) ? voices[i].base*((float)percent/100.0f) : voices[i].base;
}
static void choose(int next,u32 amount) {
    int old=selected;
    u32 previous=percent;
    selected=next;
    percent=amount;
    for (int i=0;i<LIMIT;++i) {
        Voice *v=&voices[i];
        if (!v->connection || !v->base) continue;
        int was=attenuate(i,old);
        if (was!=attenuate(i,next) || (was && amount!=previous))
            LOAD(volumeOriginal)(v->connection,v->digits,v->len,level(i));
    }
}
static int find(void *connection,usize id) {
    for (int i=0;i<LIMIT;i++)
        if (voices[i].connection==connection && voices[i].id==id) return i;
    return -1;
}
static float record(void *connection,const char *digits,usize len,float gain) {
    if (!enabled || !connection || !(gain>=0 && gain<=1000)) return gain;
    usize id=parse(digits,len);
    if (!id) return gain;
    int i=find(connection,id);
    // A real per-user adjustment can also recover a participant if this
    // library loaded after ConnectUser was already sent.
    if (i<0) {
        for (i=0;i<LIMIT && voices[i].connection;i++) {}
        if (i==LIMIT) return gain;
        Voice *v=&voices[i];
        v->connection=connection;
        v->id=id;
        v->len=(u32)len;
        for (u32 j=0;j<len;j++) v->digits[j]=digits[j];
    }
    voices[i].base=gain;
    return level(i);
}
static void onConnect(void *c,const char *id,usize n,u32 audio,const u32 *video,usize count,u8 muted,float gain) {
    AcquireSRWLockExclusive(&guard);
    gain=record(c,id,n,gain);
    LOAD(connectOriginal)(c,id,n,audio,video,count,muted,gain);
    ReleaseSRWLockExclusive(&guard);
}
static void onVolume(void *c,const char *id,usize n,float gain) {
    AcquireSRWLockExclusive(&guard);
    LOAD(volumeOriginal)(c,id,n,record(c,id,n,gain));
    ReleaseSRWLockExclusive(&guard);
}
static int participant(usize id);
static void onDisconnect(void *c,const char *digits,usize n) {
    AcquireSRWLockExclusive(&guard);
    int i=find(c,parse(digits,n));
    if (i>=0 && enabled) {
        if (selected==i) {
            choose(-1,percent);
            if (requested==voices[i].id) requestFocus(0,0);
        }
        voices[i].connection=0;
        if (requested==voices[i].id && participant(requested)<0) requestFocus(0,0);
        if (lastProfile==voices[i].id) lastProfile=0;
    }
    ReleaseSRWLockExclusive(&guard);
    LOAD(disconnectOriginal)(c,digits,n);
}
static void onDrop(void *c) {
    AcquireSRWLockExclusive(&guard);
    for (int i=0;i<LIMIT;i++) if (voices[i].connection==c) {
        if (selected==i) {
            selected=-1;
            if (requested==voices[i].id) requestFocus(0,0);
        }
        if (lastProfile==voices[i].id) lastProfile=0;
        voices[i].connection=0;
    }
    if (requested && participant(requested)<0) requestFocus(0,0);
    ReleaseSRWLockExclusive(&guard);
    LOAD(dropOriginal)(c);
}
static int participant(usize id) {
    int best=-1, size=0;
    for (int i=0;i<LIMIT;i++) if (voices[i].connection && voices[i].id==id) {
        // A shared stream can have a separate, one-person connection.
        int count=0;
        for (int j=0;j<LIMIT;j++) count+=voices[j].connection==voices[i].connection;
        if (count>size) { best=i; size=count; }
    }
    return best;
}
typedef void (*OpenProfile)(void *,const u8 *,void *,void *);
typedef void (*OpenTile)(void *,usize,usize,usize,usize,usize,usize,usize,usize,usize);
typedef void *(*VoiceCard)(void *,usize,u32,u32,void *,void *);
static OpenProfile openProfileOriginal;
static OpenTile openTileOriginal;
static VoiceCard voiceCardOriginal;
static void *voiceCardReturn;
// Discord labels a profile opened from any of its voice lists "voice user".
// Chat, member lists and DMs leave the labels empty or use other ones.
typedef struct { const char *text; usize len; } Label;
static int voiceLabel(const u8 *options) {
    static const char voice[]="voice user";
    const Label *labels=*(const Label *const *)(options+OPEN_LABELS);
    usize count=*(const usize *)(options+OPEN_LABELS+8);
    if (!labels || count>8) return 0;
    for (usize i=0;i<count;i++) {
        if (labels[i].len!=sizeof(voice)-1) continue;
        u32 k=0;
        while (k<sizeof(voice)-1 && labels[i].text[k]==voice[k]) k++;
        if (k==sizeof(voice)-1) return 1;
    }
    return 0;
}
// Counted even for someone outside this call, so Check audio can tell a missed
// click from an unknown participant.
static void noteVoiceClick(usize id) {
    AcquireSRWLockExclusive(&guard);
    if (enabled && id) {
        voiceClicks++;
        if (participant(id)>=0) armVoice(id,GetTickCount64());
    }
    ReleaseSRWLockExclusive(&guard);
}
static void onOpenProfile(void *view,const u8 *options,void *window,void *cx) {
    if (voiceLabel(options)) noteVoiceClick(*(const usize *)(options+OPEN_ID));
    LOAD(openProfileOriginal)(view,options,window,cx);
}
static void onOpenTile(void *view,usize id,usize a,usize b,usize c,usize d,usize e,usize f,usize g,usize h) {
    noteVoiceClick(id);
    LOAD(openTileOriginal)(view,id,a,b,c,d,e,f,g,h);
}
static void noteVoiceCard(usize id,int open,usize now) {
    if (open && id!=visibleVoiceCard) {
        visibleVoiceCard=id;
        if (participant(id)>=0) { voiceCards++; armVoice(id,now); }
    } else if (!open && id==visibleVoiceCard) {
        visibleVoiceCard=0;
        if (armedUser==id) armVoice(0,0);
    }
}
static void *onVoiceCard(void *out,usize id,u32 a,u32 b,void *c,void *d) {
    void *result=LOAD(voiceCardOriginal)(out,id,a,b,c,d);
    if (__builtin_return_address(0)==voiceCardReturn && result==out && id) {
        AcquireSRWLockExclusive(&guard);
        if (enabled) noteVoiceCard(id,*(const usize *)out!=0,GetTickCount64());
        ReleaseSRWLockExclusive(&guard);
    }
    return result;
}
typedef void *(*Profile)(void *,const u8 *,void *,void *,void *);
static Profile profileOriginal;
static Drop profileDropOriginal;
static void onProfileDrop(void *owner) {
    AcquireSRWLockExclusive(&guard);
    if (enabled) {
        if (lastOwner==(usize)owner) lastOwner=lastProfile=0;
        View *v=viewOf((usize)owner);
        int focused=v && v->focus;
        if (v) v->owner=0, v->focus=0;
        if (focused && !focusViews()) {
            usize now=GetTickCount64();
            closeCount++;
            if (armedUser==requested) armVoice(0,0);
            if (now-focusSince<HANDOVER_MS) endAt=now+GRACE_MS;
            else requestFocus(0,0);
        }
    }
    ReleaseSRWLockExclusive(&guard);
    LOAD(profileDropOriginal)(owner);
}
static void *onProfile(void *out,const u8 *owner,void *a,void *b,void *c) {
    usize id=*(const usize *)(owner+PROFILE_ID);
    AcquireSRWLockExclusive(&guard);
    if (enabled && id) {
        int fresh=id!=lastProfile || (usize)owner!=lastOwner;
        if (fresh) {
            lastProfile=id;
            lastOwner=(usize)owner;
            profileCount++;
        }
        usize now=GetTickCount64();
        int fromVoice=takeVoice(id,now), known=viewOf((usize)owner)!=0;
        View *v=addView((usize)owner);
        if (fresh && fromVoice && participant(id)>=0) requestFocus((usize)owner,id);
        else if (v && v->focus && requested!=id) {
            v->focus=0;
            if (!focusViews()) requestFocus(0,0);
        } else if (v && !known && requested==id && now-focusSince<HANDOVER_MS) {
            v->focus=1;
            endAt=0;
        }
    }
    ReleaseSRWLockExclusive(&guard);
    void *result=LOAD(profileOriginal)(out,owner,a,b,c);
    return result;
}

// Insert a real GPUI SVG immediately before the existing name leaf, in its
// own native flex container. Do not wrap the full row or touch badges.
typedef union { u8 bytes[32]; usize fields[4]; } Element;
typedef void *(*Row)(void *,usize,usize,usize,void *,u8,u8,u32,void *,void *);
typedef void *(*CreateNode)(void *,const void *);
typedef void *(*MoveNode)(void *,void *);
typedef void *(*SetPath)(void *,void *,const char *,usize);
typedef u8 *(*StyleOf)(void *);
typedef void (*PushChild)(void *,void *);
static Row rowOriginal;
typedef void *(*ChildDiv)(void *,void *,void *);
static ChildDiv childOriginal;
static void *rowReturn,*nameChildReturn;
static u32 drawingThread;
static usize drawingId;
static const void *callerLocation;
static const char headphones[]="icons/Headphones.svg";
static CreateNode svgNew;
static MoveNode svgIntoAny;
static SetPath svgPath;
static StyleOf divStyle;
static PushChild pushAny;
static usize remLength(float px) {
    union { float px; u32 bits; } val={px/16.0f};
    return ((usize)val.bits<<32)|1;
}
static void length(u8 *style,u32 at,float px) { *(usize *)(style+at)=remLength(px); }
static void decimalStyle(u8 *style,u32 at,float value) {
    *(u32 *)(style+at)=1;
    *(float *)(style+at+4)=value;
}
static void green(u8 *style) {
    *(u32 *)(style+136)=1;
    *(float *)(style+140)=0.41f; // hue
    *(float *)(style+144)=0.68f; // saturation
    *(float *)(style+148)=0.53f; // lightness
    *(float *)(style+152)=1.0f;
}
static __declspec(noinline) void makeHeadphones(Element *out) {
    // Exact sizes from this build's SVG layout. The constructors initialize
    // owned values, and the next builder consumes each of them.
    __declspec(align(16)) u8 fresh[SVG_SIZE], icon[SVG_SIZE];
    svgNew(fresh,callerLocation);
    svgPath(icon,fresh,headphones,sizeof(headphones)-1);
    u8 *style=*(u8 **)(icon+SVG_STYLE);
    if (style) {
        length(style,488,14);
        length(style,496,14);
        decimalStyle(style,248,0);
        green(style);
    }
    svgIntoAny(out,icon);
}
static void decorateName(void *parent) {
    Element icon;
    makeHeadphones(&icon);
    u8 *style=divStyle(parent);
    if (style) {
        length(style,440,4);
        style[633]=4; // align-items: center
    }
    pushAny((u8 *)parent+64,&icon);
}
static void *onNameChild(void *out,void *parent,void *child) {
    if (__builtin_return_address(0)==nameChildReturn && LOAD(drawingThread)==GetCurrentThreadId() &&
        LOAD(drawingId) && LOAD(shown)==LOAD(drawingId)) decorateName(parent);
    return LOAD(childOriginal)(out,parent,child);
}
static void *onRow(void *out,usize id,usize a,usize b,void *name,u8 d,u8 e,u32 f,void *g,void *h) {
    if (!id || LOAD(shown)!=id || __builtin_return_address(0)!=rowReturn)
        return LOAD(rowOriginal)(out,id,a,b,name,d,e,f,g,h);
    u32 oldThread=LOAD(drawingThread);
    usize oldId=LOAD(drawingId);
    STORE(drawingId,id);
    STORE(drawingThread,GetCurrentThreadId());
    void *result=LOAD(rowOriginal)(out,id,a,b,name,d,e,f,g,h);
    STORE(drawingThread,oldThread);
    STORE(drawingId,oldId);
    return result;
}

// Build the headphones with the functions behind that list's own muted and
// deafened icons, so Discord owns every value in the node. Leave out their
// tooltip: it would take the mouse from the row. Discord closes an open profile
// when its row gains or loses a child, so every row always has the icon and it
// takes no space until that person is focused.
typedef struct { const char *name; usize len; u8 rest[0x40]; } Icon;
typedef void *(*ListRow)(const u8 *,void *,float,void *,void *);
typedef void *(*ChildNode)(void *,void *);
typedef void *(*NewNode)(void);
typedef void *(*NameNode)(void *,const char *,usize,usize);
typedef void *(*StyleNode)(void *);
typedef u8 *(*NodeStyle)(void **);
typedef struct { u32 kind,unused,color,rest[3]; unsigned short icon,flags; } IconSpec;
typedef void *(*SetIcon)(void *,const IconSpec *);
static ListRow listRowOriginal;
static ChildNode childNodeOriginal;
static NewNode newNode;
static NameNode nameNode;
static StyleNode iconFixed, iconFlex;
static SetIcon setIcon;
static NodeStyle nodeStyle;
static void *childNode,*listNameReturn;
static const char *listIconName;
static u32 headphonesIcon;
// Icon numbers change whenever Discord adds one, so look it up by name.
static u32 findIcon(const Icon *icons,u32 count,const u8 *base,usize size) {
    static const char name[]="Headphones";
    usize at=(usize)((const u8 *)icons-base);
    if (at>size || count>0xffff || count*sizeof(Icon)>size-at) return 0;
    for (u32 i=0;i<count;i++) {
        if (icons[i].len!=sizeof(name)-1) continue;
        usize text=(usize)icons[i].name-(usize)base;
        if (text>size-sizeof(name)) continue;
        u32 k=0;
        while (k<sizeof(name)-1 && icons[i].name[k]==name[k]) k++;
        if (k==sizeof(name)-1) return i;
    }
    return 0;
}
static void *addListIcon(void *row,usize id,int visible) {
    if (!headphonesIcon) return row;
    // The same green as above, as RRGGBBAA.
    IconSpec spec={1,0,0x36d981ff,{0},(unsigned short)headphonesIcon,0x100};
    void *icon=setIcon(iconFlex(iconFixed(nameNode(newNode(),listIconName,15,id))),&spec);
    if (!visible) nodeStyle(&icon)[NODE_DISPLAY]=DISPLAY_NONE;
    return LOAD(childNodeOriginal)(row,icon);
}
static void *onChildNode(void *parent,void *child) {
    if (__builtin_return_address(0)==listNameReturn && LOAD(drawingThread)==GetCurrentThreadId() && LOAD(drawingId))
        parent=addListIcon(parent,LOAD(drawingId),LOAD(shown)==LOAD(drawingId));
    return LOAD(childNodeOriginal)(parent,child);
}
static void *onListRow(const u8 *person,void *theme,float scale,void *a,void *b) {
    u32 oldThread=LOAD(drawingThread);
    usize oldId=LOAD(drawingId);
    STORE(drawingId,*(const usize *)(person+LIST_ID));
    STORE(drawingThread,GetCurrentThreadId());
    void *result=LOAD(listRowOriginal)(person,theme,scale,a,b);
    STORE(drawingThread,oldThread);
    STORE(drawingId,oldId);
    return result;
}

// Reuse the existing notification samples in opposite order on exit.
// Keep both buffers alive for independent asynchronous playback.
#define SAMPLES 2880
typedef struct {
    u32 riff,size,wave,fmt,fmtSize;
    unsigned short format,channels;
    u32 rate,bytes;
    unsigned short align,bits;
    u32 data,dataSize;
    short sample[SAMPLES];
} Cue;
#define CUE_HEADER {0x46464952,36+SAMPLES*2,0x45564157,0x20746d66,16,1,1,24000,48000,2,16,0x61746164,SAMPLES*2,{0}}
static Cue cue=CUE_HEADER, exitCue=CUE_HEADER;
static void makeCue(void) {
    static int ready;
    if (ready) return;
    for (int j=0;j<2;j++) {
        float x=0,y=1;
        float w=j ? 0.2299f : 0.1726f;
        for (int i=0;i<1440;i++) {
            float env=(i<120 ? i/120.f : (1440-i)/1320.f);
            cue.sample[1440*j+i]=(short)(x*env*env*2900.f);
            x+=w*y; y-=w*x;
        }
    }
    for (int i=0;i<SAMPLES;i++) exitCue.sample[i]=cue.sample[(i+SAMPLES/2)%SAMPLES];
    ready=1;
}
static const Cue *soundCue(char command) {
    return command=='s' ? &cue : &exitCue;
}
static int status;
#define ATTACH(site,target,original) \
    install(context,(site).at,(void *)(target),(void **)&(original))
static int bindMedia(void) {
    u8 *base=GetModuleHandleW(L"discord_media_core.dll");
    if (!base) return 0; // May be loaded only once voice is initialized.
    if (!locate(base,media,COUNT(media))) return 3;
    if (ATTACH(media[MEDIA_DROP],onDrop,dropOriginal) ||
        ATTACH(media[MEDIA_VOLUME],onVolume,volumeOriginal) ||
        ATTACH(media[MEDIA_DISCONNECT],onDisconnect,disconnectOriginal) ||
        ATTACH(media[MEDIA_CONNECT],onConnect,connectOriginal)) return 5;
    return 1;
}
static u8 *childDiv;
static int bindInterface(u8 *base) {
    if (!locate(base,desktop,COUNT(desktop))) return 0;
    u8 *row=desktop[VOICE_ROW].at, *caller=desktop[ROW_CALLER].at;
    u8 *leaf=desktop[NAME_LEAF].at, *cardCaller=desktop[CARD_CALLER].at;
    // The return addresses below only mean something if these calls still
    // connect the functions found above.
    if (callee(caller+0x2d)!=row || leaf!=row+0x561) return 0;
    if (callee(cardCaller+0x41)!=desktop[VOICE_CARD].at) return 0;
    childDiv=callee(leaf+0x11);
    if (!isCode(childDiv,childCode) || callee(childDiv+0x43)!=desktop[PUSH_ANY].at) return 0;
    // Any static source location will do. Borrow the one this row passes to
    // its first Div: lea rdx,[rip+x].
    u8 *location=row+0x1ea;
    if (!isCode(location,"48 8d 15 ? ? ? ? 48 8d 8d ? ? ? ? e8")) return 0;
    callerLocation=location+7+(int)word(location+3);
    rowReturn=caller+0x32;
    voiceCardReturn=cardCaller+0x46;
    nameChildReturn=leaf+0x16;
    svgNew=(CreateNode)desktop[SVG_NEW].at;
    svgPath=(SetPath)(desktop[SVG_PATH].at-0x29);
    svgIntoAny=(MoveNode)(desktop[SVG_INTO_ANY].at+0x40);
    divStyle=(StyleOf)desktop[DIV_STYLE].at;
    pushAny=(PushChild)desktop[PUSH_ANY].at;
    u8 *list=desktop[LIST_ROW].at, *name=desktop[LIST_NAME].at;
    if (name<list || name>list+0x4000) return 0;
    childNode=callee(name+0x33);
    if (!isCode(childNode,childNodeCode)) return 0;
    listNameReturn=name+0x38;
    u8 *icon=desktop[LIST_ICON].at, *path=desktop[ICON_PATH].at;
    u8 *spec=callee(icon+0x10c);
    if (!isCode(spec,setIconCode)) return 0;
    newNode=(NewNode)callee(icon+0x2e);
    nameNode=(NameNode)callee(icon+0x44);
    iconFixed=(StyleNode)callee(icon+0x51);
    u8 *flex=callee(icon+0x5e);
    if (!isCode(flex,setFlexCode)) return 0;
    iconFlex=(StyleNode)flex;
    nodeStyle=(NodeStyle)callee(flex+0x1c);
    setIcon=(SetIcon)spec;
    listIconName=(const char *)(icon+0x6f+(int)word(icon+0x6b));
    headphonesIcon=findIcon((const Icon *)(path+0x11+(int)word(path+0xd)),word(path+0x53),
        base,word(base+word(base+60)+80));
    return 1;
}
EXPORT int sunbird_native_init(const Sunbird *api) {
    if (!api || api->version!=1 || !api->hook) return 1;
    if (!bindInterface(GetModuleHandleW(0))) return 2;
    context=api->context;
    install=api->hook;
    redraw=api->redraw;
    if (ATTACH(desktop[PROFILE_DROP],onProfileDrop,profileDropOriginal) ||
        ATTACH(desktop[PROFILE_VIEW],onProfile,profileOriginal) ||
        ATTACH(desktop[VOICE_ROW],onRow,rowOriginal) ||
        ATTACH(desktop[OPEN_PROFILE],onOpenProfile,openProfileOriginal) ||
        ATTACH(desktop[OPEN_TILE],onOpenTile,openTileOriginal) ||
        ATTACH(desktop[VOICE_CARD],onVoiceCard,voiceCardOriginal) ||
        install(context,childDiv,(void *)onNameChild,(void **)&childOriginal) ||
        ATTACH(desktop[LIST_ROW],onListRow,listRowOriginal) ||
        install(context,childNode,(void *)onChildNode,(void **)&childNodeOriginal)) return 4;
    makeCue();
    status=bindMedia();
    if (status>1) return status;
    AcquireSRWLockExclusive(&guard);
    enabled=1;
    ReleaseSRWLockExclusive(&guard);
    return 0;
}
static void reset(void) {
    choose(-1,20);
    STORE(marker,0);
    STORE(shown,0);
    showAt=0;
    for (int i=0;i<LIMIT;i++) voices[i].connection=0;
    requested=focusSince=endAt=lastProfile=lastOwner=profileCount=closeCount=voiceClicks=voiceCards=0;
    for (int i=0;i<VIEWS;i++) views[i].owner=0, views[i].focus=0;
    armVoice(0,0);
    visibleVoiceCard=0;
    changed=0;
}
EXPORT void sunbird_native_unload(void) {
    AcquireSRWLockExclusive(&guard);
    usize before=LOAD(shown);
    enabled=0;
    reset();
    ReleaseSRWLockExclusive(&guard);
    redrawShown(before);
}
static u32 decimal(char *dst,usize value) {
    if (value<10) { dst[0]=(char)('0'+value); return 1; }
    u32 n=decimal(dst,value/10);
    dst[n]=(char)('0'+value%10);
    return n+1;
}
// All calls run on the plugin thread. Consume profile changes here, outside
// GPUI rendering. Return only the active id and anonymous diagnostic counts.
EXPORT void focus(const char *arg,usize n,Reply reply,void *slot) {
    if (status==0 && n==1 && *arg=='?') status=bindMedia();
    char result[160];
    u32 len=0;
    int sound=0;
    AcquireSRWLockExclusive(&guard);
    usize before=LOAD(shown);
    if (enabled && n) {
        if (*arg=='-') {
            requestFocus(0,0); armVoice(0,0); changed=0; choose(-1,percent);
            // The caller may stop polling after this, so do not leave the icon.
            showAt=0; STORE(shown,0);
        }
        else if (*arg=='!') reset();
        else if (*arg=='s') sound=selected>=0 && requested==activeId();
        else if (*arg=='e') sound=selected<0;
        else if (*arg=='?') {
            usize now=GetTickCount64();
            if (endAt && now>=endAt) requestFocus(0,0);
            if (showAt && now>=showAt) { showAt=0; STORE(shown,marker); }
            if (changed) {
                int target=requested ? participant(requested) : -1;
                changed=0;
                if (target!=selected) choose(target,percent);
            }
        } else if (n<=2 && *arg>='0' && *arg<='9') {
            u32 v=*arg-'0';
            if (n==2) v=arg[1]>='0' && arg[1]<='9' ? 10*v+(arg[1]-'0') : 100;
            if (v<=90) choose(selected,v);
        }
    }
    usize after=activeId();
    if (after) len=decimal(result,after);
    result[len++]=',';
    len+=decimal(result+len,status);
    result[len++]=',';
    u32 total=0;
    for (int i=0;i<LIMIT;i++) total+=voices[i].connection!=0;
    len+=decimal(result+len,total);
    result[len++]=',';
    len+=decimal(result+len,profileCount);
    result[len++]=',';
    len+=decimal(result+len,closeCount);
    result[len++]=',';
    len+=decimal(result+len,voiceClicks);
    result[len++]=',';
    len+=decimal(result+len,voiceCards);
    ReleaseSRWLockExclusive(&guard);
    redrawShown(before);
    if (sound) PlaySoundW((const unsigned short *)soundCue(*arg),0,0x7);
    reply(slot,result,len);
}
