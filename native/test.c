// Standalone tests. No running client, hooks or playback needed.
#include "voice.c"
IMPORT __declspec(noreturn) void ExitProcess(u32);
#define CHECK(x) do { if (!(x)) ExitProcess(__LINE__); } while (0)
static float output[5];
static int calls;
static char answer[96];
static const char a[]="111111111111111111",b[]="222222222222222222",c[]="333333333333333333";
static char session[2];
static u8 card[0x2800], other[0x2800], old[0x2800];
static int closed;
static int redraws;
static void fakeRedraw(usize ctx) { CHECK(ctx==context); redraws++; }
static void closeProfile(void *owner) {
    CHECK(owner==card || owner==other || owner==old);
    closed++;
}
static int equal(float x,float y) { return x-y<0.0001f && y-x<0.0001f; }
static void capture(void *s,const char *data,usize len) {
    (void)s;
    CHECK(len<sizeof(answer));
    for (usize i=0;i<len;i++) answer[i]=data[i];
    answer[len]=0;
}
static void run(const char *arg) { focus(arg,arg[1]?2:1,capture,0); }
static void volume(void *conn,const char *id,usize len,float gain) {
    CHECK(len==18 && *id>='1' && *id<='3');
    calls++;
    output[conn==session?*id-'0':4]=gain;
}
static void join(void *conn,const char *id,usize len,u32 audio,const u32 *video,usize count,u8 muted,float gain) {
    CHECK(audio==345 && !video && count==0 && muted==1);
    volume(conn,id,len,gain);
}
static void leave(void *conn,const char *id,usize len) { (void)conn; (void)id; (void)len; }
static void drop(void *conn) { (void)conn; }
static void *profile(void *out,const u8 *owner,void *x,void *y,void *z) {
    CHECK((owner==card || owner==other || owner==old) && x==0 && y==0 && z==session);
    return out;
}
static void renderCard(u8 *owner,const char *id) {
    *(usize *)(owner+PROFILE_ID)=parse(id,18);
    CHECK(onProfile(session,owner,0,0,session)==session);
}
static int opened;
static u8 options[0x120];
static void fakeOpen(void *view,const u8 *at,void *window,void *cx) {
    CHECK(view==session && at==options && window==other && cx==card);
    opened++;
}
// Every argument, including the stack ones, must reach Discord unchanged.
static void fakeTile(void *view,usize id,usize a,usize b,usize c,usize d,usize e,usize f,usize g,usize h) {
    CHECK(view==session && id && a==1 && b==2 && c==3 && d==4 && e==5 && f==6 && g==7 && h==8);
    opened++;
}
static void openFrom(const char *id,const Label *labels,usize count) {
    int before=opened;
    *(const Label **)(options+OPEN_LABELS)=labels;
    *(usize *)(options+OPEN_LABELS+8)=count;
    *(usize *)(options+OPEN_ID)=parse(id,18);
    onOpenProfile(session,options,other,card);
    CHECK(opened==before+1);
}
static void clickVoice(const char *id) {
    static const Label labels[]={{"member",6},{"voice user",10}};
    openFrom(id,labels,2);
}
static void clickTile(const char *id) {
    int before=opened;
    onOpenTile(session,parse(id,18),1,2,3,4,5,6,7,8);
    CHECK(opened==before+1);
}
static void openCard(const char *id) {
    clickVoice(id);
    renderCard(card,id);
    run("?");
}
// Mock only the GPUI constructors. Verify the actual path and color, child
// order, and that the original name will be appended to the same container.
static __declspec(align(16)) u8 svgStyle[640], rowStyle[640];
static int pushes;
static void *fakeNew(void *out,const void *caller) { CHECK(caller==callerLocation); return out; }
static void *fakePath(void *out,void *src,const char *path,usize n) {
    CHECK(src!=out && n==20);
    for (usize i=0;i<n;++i) CHECK(path[i]=="icons/Headphones.svg"[i]);
    *(u8 **)((u8 *)out+SVG_STYLE)=svgStyle;
    return out;
}
static void *fakeSvgAny(void *out,void *src) {
    CHECK(*(u8 **)((u8 *)src+SVG_STYLE)==svgStyle);
    CHECK(*(usize *)(svgStyle+488)==remLength(14));
    CHECK(*(usize *)(svgStyle+496)==remLength(14));
    CHECK(*(u32 *)(svgStyle+136)==1 && equal(*(float *)(svgStyle+140),0.41f));
    CHECK(equal(*(float *)(svgStyle+144),0.68f) && equal(*(float *)(svgStyle+148),0.53f));
    ((Element *)out)->fields[0]=123;
    return out;
}
static u8 *fakeStyle(void *row) { CHECK(row!=0); return rowStyle; }
static void fakePush(void *dest,void *child) {
    CHECK(dest!=0);
    CHECK(((Element *)child)->fields[0]==123);
    pushes++;
}
// The newer list: its own icon helper, then the row's child function.
static int listIcons,listChildren;
static int steps;
static void *fakeNode(void) { CHECK(!steps); steps=1; return svgStyle; }
static void *fakeName(void *node,const char *name,usize len,usize id) {
    CHECK(node==svgStyle && steps==1 && name==listIconName && len==15 && id==drawingId);
    steps=2; return node;
}
static void *fakeFixed(void *node) { CHECK(node==svgStyle && steps==2); steps=3; return node; }
static u8 nodeFields[0x280];
static u8 *fakeNodeStyle(void **node) { CHECK(*node==rowStyle); return nodeFields; }
static void *fakeFlex(void *node) { CHECK(node==svgStyle && steps==3); nodeFields[NODE_DISPLAY]=1; steps=4; return node; }
static void *fakeIcon(void *node,const IconSpec *spec) {
    CHECK(node==svgStyle && steps==4 && sizeof(*spec)==0x1c);
    CHECK(spec->kind==1 && spec->color==0x36d981ff && spec->icon==2 && spec->flags==0x100);
    steps=0; listIcons++;
    return rowStyle;
}
static void *fakeChildNode(void *parent,void *child) {
    CHECK(parent==svgStyle && child==rowStyle);
    listChildren++;
    return parent;
}
static void *fakeListRow(const u8 *person,void *theme,float scale,void *a,void *b) {
    CHECK(theme==rowStyle && equal(scale,1.5f) && a==svgStyle && b==(void *)person);
    if (drawingId) {
        CHECK(drawingId==*(const usize *)(person+LIST_ID) && drawingThread==GetCurrentThreadId());
        CHECK(addListIcon(svgStyle,drawingId,shown==drawingId)==svgStyle);
    }
    return a;
}
static void testList(void) {
    static struct { Icon icons[3]; char text[40]; } data={{{0,2,{0}},{0,10,{0}},{0,10,{0}}},"HdHeadphoneXHeadphones"};
    const u8 *base=(const u8 *)&data;
    data.icons[0].name=data.text; data.icons[1].name=data.text+2; data.icons[2].name=data.text+12;
    CHECK(findIcon(data.icons,3,base,sizeof(data))==2);
    CHECK(!findIcon(data.icons,2,base,sizeof(data)));
    CHECK(!findIcon(data.icons,99,base,sizeof(data)) && !findIcon(data.icons-1,3,base,sizeof(data)));
    data.icons[2].name=(const char *)1;
    CHECK(!findIcon(data.icons,3,base,sizeof(data)));
    static u8 person[0x118];
    listRowOriginal=fakeListRow; childNodeOriginal=fakeChildNode;
    newNode=fakeNode; nameNode=fakeName; iconFixed=fakeFixed; iconFlex=fakeFlex; setIcon=fakeIcon; nodeStyle=fakeNodeStyle;
    listIconName="voice-user-icon"; headphonesIcon=2;
    *(usize *)(person+LIST_ID)=123;
    // Every row gets the same children, or Discord closes the open profile.
    // The icon only shows for the focused person.
    marker=123; shown=0; onListRow(person,rowStyle,1.5f,svgStyle,person);
    CHECK(listIcons==1 && nodeFields[NODE_DISPLAY]==DISPLAY_NONE);
    shown=124; onListRow(person,rowStyle,1.5f,svgStyle,person);
    CHECK(listIcons==2 && nodeFields[NODE_DISPLAY]==DISPLAY_NONE);
    shown=123; CHECK(onListRow(person,rowStyle,1.5f,svgStyle,person)==svgStyle);
    CHECK(listIcons==3 && listChildren==3 && nodeFields[NODE_DISPLAY]==1 && !drawingId && !drawingThread);
    // Any other caller of the shared child function is left alone.
    drawingId=123; drawingThread=GetCurrentThreadId();
    onChildNode(svgStyle,rowStyle); CHECK(listIcons==3 && listChildren==4);
    // Without the icon the row is still drawn.
    headphonesIcon=0; CHECK(addListIcon(svgStyle,123,1)==svgStyle && listChildren==4);
    drawingId=marker=shown=0; drawingThread=0;
}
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
// Use a controlled clock for expiry boundaries. A different user cannot
// consume the gesture, and the intended user cannot consume it twice.
static void testVoiceArm(void) {
    usize id=parse(a,18), otherId=parse(b,18);
    armVoice(id,1000);
    CHECK(!takeVoice(otherId,1100));
    CHECK(takeVoice(id,2500));
    CHECK(!takeVoice(id,2500));
    armVoice(id,1000);
    CHECK(!takeVoice(id,2501));
    CHECK(!takeVoice(id,1001));
    armVoice(0,0);
}
static void testVolumeBounds(void) {
    enabled=status=1;
    onConnect(session,a,18,345,0,0,1,80);
    onConnect(session,b,18,345,0,0,1,100);
    openCard(a);
    CHECK(equal(output[1],80) && equal(output[2],20));
    run("90");
    CHECK(equal(output[2],90));
    int prev=calls;
    run("91"); run("9x");
    CHECK(calls==prev && equal(output[2],90));
    run("0");
    CHECK(equal(output[1],80) && !output[2]);
    // A disconnected non-target must not end focus. Rejoining uses its
    // new base gain, rather than a previously attenuated value.
    onDisconnect(session,b,18);
    CHECK(marker==parse(a,18));
    onConnect(session,b,18,345,0,0,1,65);
    CHECK(!output[2]);
    run("-");
    CHECK(equal(output[1],80) && equal(output[2],65));
    sunbird_native_unload();
    CHECK(!enabled && !marker && participant(parse(a,18))<0);
}
// Close a profile that has been open for longer than the handover.
static void closeProfileView(u8 *owner) { focusSince=0; onProfileDrop(owner); }
// Discord replaces the view right after a click: the focus must survive.
static void testHandover(void) {
    u8 *first=card, *second=other;
    usize id=parse(a,18);
    renderCard(old,a);                        // Already open, e.g. in a DM
    openCard(a); closeProfileView(card); run("?"); CHECK(!marker);
    // New view first, then the old one goes.
    clickVoice(a); renderCard(first,a); run("?"); CHECK(marker==id);
    renderCard(second,a); renderCard(first,a);
    onProfileDrop(first); run("?"); CHECK(marker==id && !endAt && activeId()==id);
    closeProfileView(second); run("?"); CHECK(!marker && !activeId());
    // Old view first: volumes stay lowered while waiting for the new one.
    clickVoice(a); renderCard(first,a); run("?");
    onProfileDrop(first); run("?"); CHECK(marker==id && endAt && activeId()==id);
    renderCard(second,a); run("?"); CHECK(marker==id && !endAt);
    // Nothing takes over: an old view of the same person does not count.
    onProfileDrop(second); renderCard(old,a); CHECK(endAt);
    endAt=1; run("?"); CHECK(!marker && !activeId());
    // Once settled, a later profile of that person does not extend the focus.
    clickVoice(a); renderCard(first,a); run("?"); focusSince=0;
    renderCard(second,a); onProfileDrop(first); run("?"); CHECK(!marker);
    // Neither does somebody else's profile.
    onProfileDrop(second); clickVoice(a); renderCard(first,a); renderCard(second,b);
    onProfileDrop(first); CHECK(endAt);
    endAt=1; run("?"); CHECK(!marker);
    onProfileDrop(second); onProfileDrop(old);
}
void mainCRTStartup(void) {
    testLocator();
    testVoiceArm();
    CHECK(!parse(a,14) && !parse("18446744073709551616",20));
    CHECK(!parse(0,18) && !parse("11111111111111x111",18));
    CHECK(!parse("000000000000000000",18) && !parse("111111111111111111111",21));
    CHECK(parse("18446744073709551615",20)==~(usize)0);
    CHECK(parse("00111111111111111111",20)==parse(a,18));
    enabled=status=1;
    connectOriginal=join; volumeOriginal=volume; disconnectOriginal=leave;
    dropOriginal=drop; profileOriginal=profile;
    profileDropOriginal=closeProfile;
    openProfileOriginal=fakeOpen; openTileOriginal=fakeTile;
    redraw=fakeRedraw;
    onConnect(session,a,18,345,0,0,1,80);
    onConnect(session,b,18,345,0,0,1,110);
    onConnect(session+1,a,18,345,0,0,1,77);
    openCard(c);
    CHECK(!marker && answer[0]==',' && answer[3]=='3');
    // The very same user can be opened in DMs/guild members without a focus.
    renderCard(other,a); run("?"); CHECK(!marker);
    // Chat and member lists: no labels (Rust's dangling empty slice) or others.
    static const Label others[]={{"quest user",10},{"voice",5}};
    usize clicks=voiceClicks;
    openFrom(a,(const Label *)8,0); openFrom(a,others,2);
    CHECK(voiceClicks==clicks && !armedUser);
    renderCard(other,a); run("?"); CHECK(!marker);
    // Someone in a voice channel this client has not joined.
    clickVoice("444444444444444444"); CHECK(voiceClicks==clicks+1 && !armedUser);
    // People in the call view are opened by their own wrapper.
    clickTile(a); CHECK(voiceClicks==clicks+2 && armedUser==parse(a,18));
    armVoice(0,0);
    armVoice(parse(a,18),GetTickCount64()-ARM_MS-1); renderCard(other,a); run("?"); CHECK(!marker);
    // Nothing visible may change while Discord is still opening the profile.
    clickVoice(a);
    renderCard(card,a);
    CHECK(marker==parse(a,18) && !shown && !redraws && selected<0);
    CHECK(equal(output[2],110));
    run("?");
    CHECK(answer[0]=='1' && equal(output[1],80) && equal(output[2],22) && equal(output[4],77));
    CHECK(!shown && !redraws && showAt);
    showAt=1; run("?"); CHECK(shown==marker && redraws==1 && !showAt);
    run("?"); CHECK(redraws==1);
    int prev=calls;
    openCard(a); openCard(a);
    CHECK(calls==prev && profileCount==3);
    onConnect(session,c,18,345,0,0,1,60);
    CHECK(equal(output[3],12));
    onVolume(session,b,18,50);
    CHECK(equal(output[2],10));
    // Closing restores the latest individual levels, even on a reused view.
    closeProfileView(card);
    CHECK(!marker && shown==parse(a,18) && redraws==1 && selected>=0);
    run("?");
    CHECK(!marker && answer[0]==',' && equal(output[2],50) && equal(output[3],60) && closeCount==1);
    CHECK(redraws==1); showAt=1; run("?"); CHECK(!shown && redraws==2);
    prev=calls;
    renderCard(card,a);
    closeProfileView(card);
    run("?");
    CHECK(!marker && calls==prev);
    openCard(a);
    CHECK(marker==parse(a,18) && equal(output[2],10));
    // The old view can be released after the new one has opened.
    clickVoice(b); renderCard(other,b);
    CHECK(marker==parse(b,18) && activeId()==parse(a,18));
    closeProfileView(card);
    CHECK(marker==parse(b,18));
    run("?");
    CHECK(marker==parse(b,18) && equal(output[1],16));
    clickVoice(b); renderCard(card,b);
    run("?");
    closeProfileView(other);
    run("?");
    CHECK(marker==parse(b,18));
    closeProfileView(card);
    run("?");
    CHECK(!marker && closed==5 && equal(output[1],80));
    openCard(b);
    CHECK(equal(output[1],16) && equal(output[2],50) && equal(output[3],12));
    run("0");
    CHECK(!output[1] && !output[3]);
    run("30");
    CHECK(equal(output[1],24) && equal(output[3],18));
    showAt=1; run("?"); CHECK(shown==parse(b,18));
    int seen=redraws;
    run("-"); CHECK(!shown && !showAt && redraws==seen+1);
    renderCard(card,b); run("?");
    CHECK(!marker && equal(output[1],80) && equal(output[2],50) && equal(output[3],60));
    closeProfileView(card);
    openCard(b);
    CHECK(marker==parse(b,18));
    openCard(a);
    onDisconnect(session,a,18);
    CHECK(!marker && equal(output[2],50) && equal(output[3],60));
    openCard(c);
    onDrop(session+1);
    CHECK(marker==parse(c,18));
    onDrop(session);
    CHECK(!marker);
    onConnect(session,a,18,345,0,0,1,80);
    onConnect(session,b,18,345,0,0,1,110);
    openCard(a);
    CHECK(equal(output[2],33));
    run("!");
    CHECK(equal(output[2],110) && !marker && participant(parse(a,18))<0);
    onConnect(session,a,18,345,0,0,1,80);
    onVolume(session,b,18,110);
    openCard(a);
    CHECK(equal(output[2],22));
    closeProfileView(card); run("?");
    testHandover();
    // The alternate voice-specific popover is armed only on a new opening.
    noteVoiceCard(parse(b,18),1,GetTickCount64());
    renderCard(other,b); run("?"); CHECK(marker==parse(b,18));
    closeProfileView(other); run("?"); CHECK(!marker);
    noteVoiceCard(parse(b,18),1,GetTickCount64());
    renderCard(card,b); run("?"); CHECK(!marker);
    closeProfileView(card);
    noteVoiceCard(parse(b,18),0,GetTickCount64());
    noteVoiceCard(parse(b,18),1,GetTickCount64());
    renderCard(card,b); run("?"); CHECK(marker==parse(b,18));
    // Unloading cannot wait: nothing would clear the icon later.
    showAt=1; run("?"); CHECK(shown);
    int drawn=redraws;
    sunbird_native_unload();
    CHECK(!shown && !showAt && redraws==drawn+1);
    CHECK(!enabled && !marker && equal(output[2],110) && equal(output[1],80));
    testVolumeBounds();
    svgNew=fakeNew;
    svgPath=fakePath;
    svgIntoAny=fakeSvgAny;
    divStyle=fakeStyle;
    pushAny=fakePush;
    u8 parent[136]={0};
    decorateName(parent);
    testList();
    CHECK(pushes==1 && rowStyle[633]==4 && *(usize *)(rowStyle+440)==remLength(4));
    makeCue();
    CHECK(sizeof(cue)==44+SAMPLES*2 && !cue.sample[0] && cue.sample[140] && !cue.sample[SAMPLES-1]);
    CHECK(soundCue('s')==&cue && soundCue('e')==&exitCue);
    CHECK(exitCue.rate==cue.rate && exitCue.dataSize==cue.dataSize && exitCue.sample[140]!=cue.sample[140]);
    for (int i=0;i<SAMPLES;i++) CHECK(exitCue.sample[i]==cue.sample[(i+SAMPLES/2)%SAMPLES]);
    ExitProcess(0);
}
