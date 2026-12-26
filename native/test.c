#include "voice.c"
IMPORT void ExitProcess(u32);
static u8 app[1600],entity[1100],slot[24],audio[64],id[8]={1};
static int calls,updates;
static u8 state,lock;
static u8 *getVoice(u8 *a) { return a==app ? id : 0; }
static u8 *getService(u8 *a) { return a==app ? audio : 0; }
static u8 disabled(u8 *a) { return a!=audio+32 || lock; }
static u8 current(u8 *p,u8 *a) { return p==entity+0x330 && a==audio+32 && state; }
static void change(void *x,u8 value,void *w,u8 *a) {
    if (x || w || a!=app) ExitProcess(10);
    calls++;
    state=value;
}
static void done(u8 *a) { if (a==app) updates++; }
static void ignoreChange(void *x,u8 value,void *w,u8 *a) {
    (void)x; (void)value; (void)w; (void)a;
}
static int crossings(const Cue *cue) {
    int count=0;
    for (int i=1;i<GAP;i++) if (cue->sample[i-1]<=0 && cue->sample[i]>0) count++;
    return count;
}
#define CHECK(x) do { if (!(x)) ExitProcess(__LINE__); } while (0)
static void testSignatureGuard(void) {
    u8 image[256]={0};
    Site site={160,5,0x4f9f2cabu};
    CHECK(!matches(0,200,&site,1));
    CHECK(!matches(image,200,&site,1));
    image[0]='M'; image[1]='Z'; image[60]=64;
    image[64]='P'; image[65]='E';
    image[68]=0x64; image[69]=0x86;
    image[88]=11; image[89]=2;
    image[145]=1;
    for (usize i=0;i<5;i++) image[160+i]="hello"[i];
    CHECK(matches(image,200,&site,1));
    image[72]=123;
    image[145]=0; image[144]=220;
    CHECK(matches(image,200,&site,1));
    CHECK(!matches(image,221,&site,1));
    image[160]='H';
    CHECK(!matches(image,200,&site,1));
    image[160]='h';
    site.rva=218;
    CHECK(!matches(image,200,&site,1));
}
void mainCRTStartup(void) {
    testSignatureGuard();
    makeCues();
    if (sizeof(Cue)!=44+2*SAMPLES || up.size+8!=sizeof(Cue)) ExitProcess(11);
    if (crossings(&up)<35 || crossings(&down)<crossings(&up)+9) ExitProcess(12);
    if (up.sample[SAMPLES-1] || down.sample[SAMPLES-1]) ExitProcess(13);
    voice=getVoice; service=getService; checked=current; blocked=disabled; press=change; finish=done;
    *(u8 **)(app+0x30)=slot; app[0x38]=1;
    slot[4]=1; *(u8 **)(slot+8)=entity;
    audio[32]=1; entity[0x3e9]=2;
    if (toggle(app)!='1' || toggle(app)!='0' || calls!=2) ExitProcess(1);
    lock=1;
    if (toggle(app)!='d') ExitProcess(2);
    lock=0; entity[0x3e9]=0;
    if (toggle(app)!='d') ExitProcess(3);
    entity[0x3e9]=2; slot[4]=2;
    if (toggle(app)!='x') ExitProcess(4);
    slot[4]=1; pending=GetTickCount64()+1000;
    app[0x5e8]=2; onFinish(app);
    if (calls!=2) ExitProcess(5);
    app[0x5e8]=1; onFinish(app); onFinish(app);
    if (calls!=3 || updates!=3 || result!='1') ExitProcess(6);
    pending=3; onFinish(app);
    if (calls!=3 || result!='x') ExitProcess(7);
    pending=GetTickCount64()+1000; sunbird_native_unload(); onFinish(app);
    press=ignoreChange;
    if (toggle(app)!='-') ExitProcess(14);
    state=0;
    if (toggle(app)!='+') ExitProcess(15);
    press=change;
    pending=1; onFinish(app);
    if (result!='+' || calls!=3) ExitProcess(16);
    state=1;
    pending=1; onFinish(app);
    if (result!='1' || calls!=3) ExitProcess(17);
    state=0;
    pending=2; onFinish(app);
    if (result!='0' || calls!=3) ExitProcess(18);
    ExitProcess(calls==3 ? 0 : 8);
}
