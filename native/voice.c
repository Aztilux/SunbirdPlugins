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
typedef struct { u32 rva, bytes, fnv; } Site;
static const Site desktop[] = {
    {0xa8f1ff0, 52, 0x2a3d4662},
    {0x5612945, 320, 0x233376b3},
    {0x900bf78, 128, 0xce2e3be0},
    {0xc8e13a0, 96, 0xd5e00b77},
    {0x8f0db87, 160, 0x2f314db3},
    {0x57f7340, 34, 0x4f19f61c},
    {0x58d8a06, 473, 0x8ea0f6eb},
    {0x5b24a70, 720, 0x18f478f7},
    {0xa8cf030, 152, 0x3e653e5d},
};
static u32 word(const u8 *p) {
    return p[0] | (u32)p[1]<<8 | (u32)p[2]<<16 | (u32)p[3]<<24;
}
#define COUNT(xs) (sizeof(xs)/sizeof((xs)[0]))
static int matches(const u8 *base,u32 requiredEnd,const Site *sites,usize count) {
    if (!base || base[0]!='M' || base[1]!='Z') return 0;
    const u8 *pe=base+word(base+60);
    // Check the mapped ranges and code we use, independent of the build timestamp.
    if (word(pe)!=0x4550 || (word(pe+4)&0xffff)!=0x8664 || (word(pe+24)&0xffff)!=0x20b) return 0;
    u32 size=word(pe+80);
    if (size<requiredEnd) return 0;
    for (usize i=0;i<count;i++) {
        const Site *s=sites+i;
        if (s->rva>=size || s->bytes>size-s->rva) return 0;
        u32 h=2166136261u;
        for (u32 j=0;j<s->bytes;++j) h=(h^base[s->rva+j])*16777619u;
        if (h!=s->fnv) return 0;
    }
    return 1;
}

// Only the GPUI thread uses the borrowed entity and audio service.
// The plugin thread sends a single expiring request, never an App pointer.
typedef void (*Finish)(u8 *);
typedef u8 *(*Global)(u8 *);
typedef u8 (*Blocked)(u8 *);
typedef u8 (*Checked)(u8 *,u8 *);
typedef void (*Switch)(void *,u8,void *,u8 *);
static Finish finish;
static Global voice,service;
static Blocked blocked;
static Checked checked;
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
    u8 *prefs=entity+0x330;
    if (prefs[0xb9]!=2 || blocked(audio+0x20)) return 'd';
    return checked(prefs,audio+0x20) ? '1' : '0';
}
static u8 toggle(u8 *app) {
    u8 before=readState(app);
    if (before!='0' && before!='1') return before;
    u8 next=before=='0';
    // The Phoenix closure is zero-sized and only reads DL and R9.
    press(0,next,0,app);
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
static void onFinish(u8 *app) {
    usize end=__atomic_load_n(&pending,__ATOMIC_ACQUIRE);
    if (end && *(usize *)(app+0x5e8)==1 &&
        __atomic_compare_exchange_n(&pending,&end,0,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) {
        // Reserve 1 and 2 for read-only checks, separate from deadlines.
        u8 state='x';
        if (end==1 || end==2) state=confirm(app,end==1 ? '+' : '-');
        else if (GetTickCount64()<end) state=toggle(app);
        __atomic_store_n(&result,state,__ATOMIC_RELEASE);
    }
    finish(app);
}
EXPORT int sunbird_native_init(const Sunbird *api) {
    if (!api || api->version!=1 || !api->hook || !api->redraw) return 1;
    u8 *base=GetModuleHandleW(0);
    if (!matches(base,0x13680e90+sizeof(usize),desktop,COUNT(desktop))) return 2;
    if (*(u8 **)(base+0x13680e90)!=base+desktop[5].rva) return 2;
    makeCues();
    voice=(Global)(base+desktop[1].rva);
    service=(Global)(base+desktop[2].rva);
    blocked=(Blocked)(base+desktop[3].rva);
    checked=(Checked)(base+desktop[4].rva);
    press=(Switch)(base+desktop[5].rva);
    context=api->context;
    redraw=api->redraw;
    return api->hook(context,base+desktop[0].rva,onFinish,(void **)&finish) ? 3 : 0;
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
