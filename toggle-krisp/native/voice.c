// Sunbird native ABI v1. Windows x64.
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
IMPORT usize GetTickCount64(void);
IMPORT int PlaySoundW(const unsigned short *,void *,u32);
int _fltused=0;

// Two soft, overlapping pips. Keep the WAVs alive for asynchronous playback.
enum { NOTE=2880, GAP=1440, SAMPLES=NOTE+GAP };
typedef struct {
    u32 riff,size,wave,fmt,fmtSize;
    unsigned short format,channels;
    u32 rate,bytes;
    unsigned short align,bits;
    u32 data,dataSize;
    short sample[SAMPLES];
} Cue;
#define HEADER {0x46464952,36+SAMPLES*2,0x45564157,0x20746d66,16,1,1,24000,48000,2,16,0x61746164,SAMPLES*2,{0}}
static Cue up=HEADER,down=HEADER;
static void makeCues(void) {
    static int ready;
    if (ready) return;
    for (int high=0;high<2;high++) {
        float x=0,y=1,w=high ? 0.2175f : 0.1629f;
        for (int i=0;i<NOTE;i++) {
            float env=i<144 ? i/144.f : (NOTE-i)/(float)(NOTE-144);
            float tone=x*(1.f+0.12f*y);
            short sample=(short)(tone*env*env*3500.f);
            up.sample[i+high*GAP]+=sample;
            down.sample[i+(1-high)*GAP]+=sample;
            x+=w*y;
            y-=w*x;
        }
    }
    ready=1;
}
// Find code by its instructions instead of a fixed address, so a Phoenix
// update that only moves functions keeps working. "?" skips relocated bytes
// (call targets and RIP offsets). Structure offsets stay in the signature: a
// layout change must fail here, before any hook is installed.
// ">" marks the rarest four fixed bytes, which the scan looks for first.
typedef struct { const char *code; u8 *at; } Site;
typedef struct { u8 byte[256], fixed[256]; u32 len, anchor, found; } Signature;
#define COUNT(xs) (sizeof(xs)/sizeof((xs)[0]))
#define SITES 16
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
enum { UPDATE_END, AUDIO_SERVICE, SWITCH_STATE, SWITCH_PRESS };
static Site desktop[]={
    // End of a GPUI update, with the count of pending updates.
    [UPDATE_END]={"56 48 83 ec 20 48 89 ce 48 >8b 81 f0 05 00 00 48 83 f8 01 75 0f 48 89 f1 e8 ? ? ? ? 48 8b 86 "
     "f0 05 00 00 48 ff c8 48 89 86 f0 05 00 00 48 83 c4 20 5e c3",0},
    // The current account's audio service, or 0.
    [AUDIO_SERVICE]={"41 57 41 56 41 55 41 54 56 57 55 53 48 81 ec a8 00 00 00 66 44 0f 7f 84 24 90 00 00 00 66 0f "
     "7f bc 24 80 00 00 00 66 0f 7f >74 24 70 e8 ? ? ? ? 48 85 c0 0f 84 ? ? ? ? 48 89 c6 48 8b 40 "
     "48 48 8b 7e 58 48 8b 4e 60 48 89 4c 24 28 48 85 c0 0f 84 ? ? ? ? 48 8b 5e 40 48 8d 04 c3 48 "
     "89 44 24 38 66 0f 76 f6 48 83 be c8 00 00 00 00 0f 84 ? ? ? ? 48 8d 8e d0 00 00 00",0},
    // What noise-cancellation-popout-switch shows: checked and disabled.
    [SWITCH_STATE]={"56 57 55 53 48 83 ec 28 48 >89 d6 8b b9 a0 00 00 00 31 ed 40 80 ff 02 40 0f 95 c5 e8 ? ? ? ? "
     "89 c3 48 89 f1 e8 ? ? ? ? c1 e7 18 0f b6 c0 c1 e0 10 09 f8 c1 e5 08 09 c5 0f b6 c3 09 e8 48 "
     "83 c4 28 5b 5d 5f 5e c3",0},
    // What pressing that switch runs.
    [SWITCH_PRESS]={"48 83 ec 28 4c 89 c1 4c 8d 4c 24 >27 41 88 11 ba 01 00 00 00 41 b0 01 e8 ? ? ? ? 90 48 83 c4 "
     "28 c3",0},
};
// The rest is reached by following the calls the switch itself makes.
static const char setCancellationCode[]=
    "55 41 57 41 56 41 55 41 54 56 57 53 48 81 ec a8 01 00 00 48 8d ac 24 80 00 00 00 48 c7 85 20 "
    "01 00 00 fe ff ff ff 4d 89 cf 44 88 c3 89 d7 48 89 ce 4c 8d 65 58 4c 89 e1 48 89 f2 e8 ? ? ? "
    "? 48 8d 4e 28 41 8b 14 24 45 8b 44 24 04 e8 ? ? ? ? 90 49 89 c5 48 85 c0 0f 84 ? ? ? ?";
static const char voiceHandleCode[]=
    "56 57 48 83 ec 48 48 89 ce 48 8d 7c 24 28 48 89 f9 e8 ? ? ? ? 83 3f 00 74 1b 0f 10 44 24 28 "
    "0f 10 4c 24 38 0f 11 4e 10 0f 11 06 48 89 f0 48 83 c4 48 5f 5e c3";
static const char voiceLookupCode[]=
    "56 48 83 ec 20 48 89 ce 48 89 d1 e8 ? ? ? ? 48 85 c0 74 0d 48 89 f1 48 89 c2 e8 ? ? ? ? eb "
    "06 c7 06 00 00 00 00 48 89 f0 48 83 c4 20 5e c3";
static const char voiceGlobalCode[]=
    "41 57 41 56 41 55 41 54 56 57 55 53 48 83 ec 78 66 44 0f 7f 44 24 60 66 0f 7f 7c 24 50 66 0f "
    "7f 74 24 40 f3 0f 6f 05 ? ? ? ? 66 0f 7f 44 24 20 48 83 b9 e0 04 00 00 00 0f 84 ? ? ? ? 48 "
    "89 ce 48 81 c1 e8 04 00 00 48 8d 7c 24 20 48 89 fa e8 ? ? ? ? 48 89 c3 48 c1 e8 39";
static const char entityCode[]=
    "55 56 57 48 83 ec 30 48 8d 6c 24 30 48 c7 45 f8 fe ff ff ff 48 83 79 48 00 75 7d 44 89 c7 89 "
    "d6 48 c7 41 48 ff ff ff ff 48 8b 41 60 48 85 c0 48 89 4d f0 74 11 48 8b 49 58 48 c1 e0 05 48 "
    "01 c1 48 83 c1 e0 eb 07 48 81 c1 b8 00 00 00 89 f2 41 89 f8 e8 ? ? ? ? 90 48 8b 4d f0 48 ff "
    "41 48 89 f8 48 39 41 10 76 26 48 8b 49 08 4c 8d 04 40 31 c0 42 80 3c c1 00 75 17 42 39 74 c1 "
    "04 75 10 4a 8d 0c c1 48 8b 41 08 48 8b 51 10 eb 02 31 c0";
#define PREFS 0x320
static const char prefsCode[]="49 8d 96 20 03 00 00";

// Only the GPUI thread uses the borrowed entity and audio service.
// The plugin thread sends a single expiring request, never an App pointer.
typedef void (*Finish)(u8 *);
typedef u8 *(*Global)(u8 *);
typedef u32 (*State)(u8 *,u8 *);
typedef void (*Switch)(void *,u8,u8 *);
static Finish finish;
static Global voice,service;
static State switchState;
static Switch press;
static usize pending;
static u8 result;
static usize context;
static void (*redraw)(usize);

static u8 readState(u8 *app) {
    // Same generation/index check as Phoenix's entity lookup. Skip absent
    // or borrowed entities, including during sign-out.
    u8 *id=voice(app);
    if (!id || !word(id)) return 'x';
    usize index=word(id+4);
    if (index>=*(usize *)(app+0x38)) return 'x';
    u8 *slot=*(u8 **)(app+0x30)+24*index;
    if (*slot || word(slot+4)!=word(id)) return 'x';
    u8 *entity=*(u8 **)(slot+8);
    u8 *audio=service(app);
    if (!entity || !audio || !*(usize *)(audio+0x20)) return 'x';
    // Mirror noise-cancellation-popout-switch, including its disabled
    // state for managed input profiles and system processing.
    // Bit 0 is the switch; bits 8 and 16 are Phoenix's reasons to disable it.
    u32 state=switchState(entity+PREFS,audio+0x20);
    if (state&0x10100) return 'd';
    return state&1 ? '1' : '0';
}
static u8 toggle(u8 *app) {
    u8 before=readState(app);
    if (before!='0' && before!='1') return before;
    u8 next=before=='0';
    // The Phoenix handler is zero-sized and only reads DL and R8.
    press(0,next,app);
    // Reacquire the entity after the callback, which may replace it.
    u8 after=readState(app);
    // Phoenix can finish starting Krisp on a later update. Remember the
    // target so subsequent updates only read the switch, never press it.
    return after=='0'+next ? after : (next ? '+' : '-');
}
static u8 confirm(u8 *app,u8 target) {
    u8 state=readState(app);
    return state==(target=='+' ? '1' : '0') ? state : target;
}
// Checked by the UPDATE_END signature.
#define PENDING_UPDATES 0x5f0
static void onFinish(u8 *app) {
    usize end=__atomic_load_n(&pending,__ATOMIC_ACQUIRE);
    if (end && *(usize *)(app+PENDING_UPDATES)==1 &&
        __atomic_compare_exchange_n(&pending,&end,0,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) {
        // Reserve 1 and 2 for read-only checks, separate from deadlines.
        u8 state='x';
        if (end==1 || end==2) state=confirm(app,end==1 ? '+' : '-');
        else if (GetTickCount64()<end) state=toggle(app);
        __atomic_store_n(&result,state,__ATOMIC_RELEASE);
    }
    finish(app);
}
static int bindSwitch(u8 *base) {
    if (!locate(base,desktop,COUNT(desktop))) return 0;
    u8 *set=callee(desktop[SWITCH_PRESS].at+0x17);
    if (!isCode(set,setCancellationCode) || !isCode(set+0x185,prefsCode)) return 0;
    if (!isCode(callee(set+0x4d),entityCode)) return 0;
    u8 *handle=callee(set+0x3b);
    if (!isCode(handle,voiceHandleCode)) return 0;
    u8 *lookup=callee(handle+0x11);
    if (!isCode(lookup,voiceLookupCode)) return 0;
    u8 *global=callee(lookup+0xb);
    if (!isCode(global,voiceGlobalCode)) return 0;
    voice=(Global)global;
    service=(Global)desktop[AUDIO_SERVICE].at;
    switchState=(State)desktop[SWITCH_STATE].at;
    press=(Switch)desktop[SWITCH_PRESS].at;
    return 1;
}
EXPORT int sunbird_native_init(const Sunbird *api) {
    if (!api || api->version!=1 || !api->hook || !api->redraw) return 1;
    if (!bindSwitch(GetModuleHandleW(0))) return 2;
    makeCues();
    context=api->context;
    redraw=api->redraw;
    return api->hook(context,desktop[UPDATE_END].at,onFinish,(void **)&finish) ? 3 : 0;
}
EXPORT void sunbird_native_unload(void) {
    __atomic_store_n(&pending,0,__ATOMIC_RELEASE);
}
EXPORT void krisp(const char *arg,usize n,Reply reply,void *slot) {
    if (n==1 && *arg=='t') {
        __atomic_store_n(&result,'?',__ATOMIC_RELEASE);
        __atomic_store_n(&pending,GetTickCount64()+1200,__ATOMIC_RELEASE);
        redraw(context);
    }
    if (n==1 && *arg=='-') sunbird_native_unload();
    char state=__atomic_load_n(&result,__ATOMIC_ACQUIRE);
    if (n==1 && *arg=='r' && (state=='+' || state=='-')) {
        __atomic_store_n(&pending,state=='+' ? 1 : 2,__ATOMIC_RELEASE);
        redraw(context);
    }
    if (n==1 && ((*arg=='s' && state=='1') || (*arg=='e' && state=='0'))) {
        const Cue *cue=state=='1' ? &up : &down;
        PlaySoundW((const unsigned short *)cue,0,0x7); // ASYNC | NODEFAULT | MEMORY
    }
    reply(slot,&state,1);
}
