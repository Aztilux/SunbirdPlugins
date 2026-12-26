#include "voice.c"
IMPORT void ExitProcess(u32);
static u8 app[1600],entity[1100],slot[24],audio[64],id[8]={1};
static int calls,updates;
static u8 state,lock;
static u8 *getVoice(u8 *a) { return a==app ? id : 0; }
static u8 *getService(u8 *a) { return a==app ? audio : 0; }
// The bits Phoenix returns: checked, custom profile required, blocked, profile.
static u8 profileKind=2;
static u32 current(u8 *p,u8 *a) {
    if (p!=entity+PREFS || a!=audio+32) ExitProcess(9);
    return state | (u32)(profileKind!=2)<<8 | (u32)lock<<16 | (u32)profileKind<<24;
}
static void change(void *x,u8 value,u8 *a) {
    if (x || a!=app) ExitProcess(10);
    calls++;
    state=value;
}
static void done(u8 *a) { if (a==app) updates++; }
static void ignoreChange(void *x,u8 value,u8 *a) {
    (void)x; (void)value; (void)a;
}
static int crossings(const Cue *cue) {
    int count=0;
    for (int i=1;i<GAP;i++) if (cue->sample[i-1]<=0 && cue->sample[i]>0) count++;
    return count;
}
#define CHECK(x) do { if (!(x)) ExitProcess(__LINE__); } while (0)
// A small mapped image with one executable section.
static u8 image[0x1200];
static void testLocator(void) {
    Site one={"68 65 >6c 6c 6f 21 e8 ? ? ? ? 90",0};
    CHECK(!locate(0,&one,1) && !locate(image,&one,1));
    image[0]='M'; image[1]='Z'; image[60]=64;
    image[64]='P'; image[65]='E';
    image[68]=0x64; image[69]=0x86;
    image[70]=1;                       // One section
    image[84]=0xf0;                    // Optional header size
    image[88]=11; image[89]=2;
    image[145]=0x12;                   // SizeOfImage
    u8 *section=image+64+24+0xf0;
    section[9]=2; section[13]=0x10;    // 0x200 bytes at 0x1000
    section[39]=0x20;                  // Executable
    static const u8 code[]={'h','e','l','l','o','!',0xe8,1,2,0,0,0x90};
    u8 *text=image+0x1000;
    for (u32 i=0;i<sizeof(code);i++) text[0x43+i]=code[i];
    CHECK(locate(image,&one,1) && one.at==text+0x43);
    CHECK(callee(one.at+6)==text+0x43+11+0x201 && !callee(one.at));
    CHECK(isCode(one.at,one.code) && !isCode(one.at+1,one.code) && !isCode(0,one.code));
    // A moved function is still found; relocated bytes do not matter.
    text[0x43]=0;
    for (u32 i=0;i<sizeof(code);i++) text[0x1f4+i]=code[i];
    text[0x1f4+7]=99;
    CHECK(locate(image,&one,1) && one.at==text+0x1f4);
    // Ambiguous, changed, truncated or non-executable code is refused.
    text[0x43]='h';
    CHECK(!locate(image,&one,1));
    text[0x43]=0; text[0x1f4+5]='?';
    CHECK(!locate(image,&one,1));
    text[0x1f4+5]='!'; section[8]=0xff; section[9]=1;
    CHECK(!locate(image,&one,1));
    section[8]=0; section[9]=2; section[39]=0;
    CHECK(!locate(image,&one,1));
    section[39]=0x20; section[9]=3;
    CHECK(!locate(image,&one,1));
    // Every signature here must be well formed, with its rarest bytes fixed.
    for (u32 i=0;i<COUNT(desktop);i++) {
        static Signature s;
        parseCode(&s,desktop[i].code);
        CHECK(s.len>=30 && s.len<sizeof(s.byte) && s.anchor+4<=s.len);
        for (u32 k=0;k<4;k++) CHECK(s.fixed[s.anchor+k]);
    }
}
void mainCRTStartup(void) {
    testLocator();
    makeCues();
    if (sizeof(Cue)!=44+2*SAMPLES || up.size+8!=sizeof(Cue)) ExitProcess(11);
    if (crossings(&up)<35 || crossings(&down)<crossings(&up)+9) ExitProcess(12);
    if (up.sample[SAMPLES-1] || down.sample[SAMPLES-1]) ExitProcess(13);
    voice=getVoice; service=getService; switchState=current; press=change; finish=done;
    *(u8 **)(app+0x30)=slot; app[0x38]=1;
    slot[4]=1; *(u8 **)(slot+8)=entity;
    audio[32]=1;
    if (toggle(app)!='1' || toggle(app)!='0' || calls!=2) ExitProcess(1);
    lock=1;
    if (toggle(app)!='d') ExitProcess(2);
    lock=0; profileKind=0;
    if (toggle(app)!='d') ExitProcess(3);
    profileKind=2; slot[4]=2;
    if (toggle(app)!='x') ExitProcess(4);
    slot[4]=1; pending=GetTickCount64()+1000;
    app[PENDING_UPDATES]=2; onFinish(app);
    if (calls!=2) ExitProcess(5);
    app[PENDING_UPDATES]=1; onFinish(app); onFinish(app);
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
