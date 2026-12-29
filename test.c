#include <stdint.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <wchar.h>
static DWORD fake_exe(HMODULE m,LPWSTR buf,DWORD size) {
    (void)m; (void)size;
    wcscpy(buf,L"D:\\test\\native\\tequila.exe");return (DWORD)wcslen(buf);
}
#undef assert
#define assert(e) do { if(!(e)){fprintf(stderr,"fail %d: %s\n",__LINE__,#e);exit(1);} } while(0)
static int pg, ctrl, buttons[256];
static HWND wnd;
static uint64_t ms=1;
static SHORT fake_key(int code) {
    return (buttons[code] || (code==VK_PRIOR && pg) || (code==VK_CONTROL && ctrl)) ? (SHORT)0x8000 : 0;
}
#define GetAsyncKeyState fake_key
#define GetForegroundWindow() wnd
#define GetTickCount64() ms
static int visible=1;
static BOOL visible_test(HWND w) {return w!=NULL && visible;}
#define GetModuleFileNameW fake_exe
#define IsWindowVisible visible_test
#include <xinput.h>
static XINPUT_STATE fakepad;
static int fake_connected=1;
static DWORD WINAPI fake_pad(DWORD slot,XINPUT_STATE *s) {
    assert(slot==0);*s=fakepad;return fake_connected?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED;
}
#define XInputGetState fake_pad
#include "AutoDriveView.c"
#undef GetModuleFileNameW
#undef IsWindowVisible
static int ride=0, changes=0, calls=0, detached=0;
static void VISE_CALL logger(void *unused,vise_log_level_t l,vise_str_view_t s){
    (void)unused;(void)l;printf("%.*s\n",(int)s.len,s.data);
}
static vise_status_t VISE_CALL reg_cb(void *ctx,vise_tick_fn cb,void *user,vise_handle_t *out) {
    (void)ctx;(void)user;assert(cb==on_tick);out->id=22;return VISE_OK;
}
static vise_status_t VISE_CALL unreg_cb(void *ctx,vise_handle_t h) {
    (void)ctx;assert(h.id==22);detached++;return VISE_OK;
}
static int menu, paused, aim, cinema, back, gamecam=1, writes, fail_cam;
static float heading, steer, lookx, looky;
static vise_status_t VISE_CALL mock_menu(void *ctx,int32_t *o) {
    (void)ctx;*o=menu;return VISE_OK;
}
static float unpack(uint64_t cell) {
    uint32_t b=(uint32_t)cell;float f;memcpy(&f,&b,4);return f;
}
static vise_status_t mock_extra(uint64_t hash,vise_native_ctx_v1 *c) {
    if(hash==SET_CONTROL) {
        assert(c->arg_count==3 && c->args[0]==0 && c->args[1]==LOOK_LR);
        assert(!menu && !paused && gamecam && !cinema && !aim && !back && ride==1);
        float val=unpack(c->args[2]);assert(magnitude(val)<=.540001f);
        c->return_count=1;c->returns[0]=!fail_cam;
        if(!fail_cam) {heading-=.016f*2.2f*val;writes++;}
        return VISE_OK;
    }
    c->return_count=1;
    if(hash==PAD_NORMAL) {
        assert(c->arg_count==2 && !c->args[0]);
        uint32_t a=(uint32_t)c->args[1];
        assert(a==VEH_MOVE_LR || a==LOOK_LR || a==LOOK_UD);
        c->returns[0]=bits(a==VEH_MOVE_LR?steer:(a==LOOK_LR?lookx:looky));return VISE_OK;
    }
    assert(!c->arg_count);
    switch(hash) {
        case GAME_PAUSED:c->returns[0]=paused;break;
        case GAME_CAM:c->returns[0]=gamecam;break;
        case AIM_CAM:c->returns[0]=aim;break;
        case CINEMA_CAM:c->returns[0]=cinema;break;
        case LOOK_BACK:c->returns[0]=back;break;
        case CAM_YAW:c->returns[0]=bits(heading);break;

        default:assert(0);
    }
    return VISE_OK;
}
static vise_status_t VISE_CALL invoke(void *ctx,uint64_t hash,vise_native_ctx_v1 *c) {
    (void)ctx;assert(c->size==sizeof(*c));
    if(hash!=PED_ID && hash!=RIDING) return mock_extra(hash,c);
    calls++;
    if(hash==0x6471F11FF69D8A77ULL) {
        assert(c->arg_count==0);if(ride==-1)return VISE_ERR_UNAVAILABLE;
        c->return_count=2;
        if(ride!=-2){c->returns[0]=7;c->returns[1]=19;} return VISE_OK;
    }
    assert(hash==0xE2DA35F466854298ULL && c->arg_count==5 && c->args[0]==7 && c->args[1]==19 && !c->args[2]&&!c->args[3]&&!c->args[4]);
    if(ride==-3)return VISE_ERR_UNAVAILABLE;
    c->return_count=1;c->returns[0]=ride;return VISE_OK;
}
static void manual(int on) {
    FILE *f=_wfopen(view.ini,L"wb");assert(f);
    fprintf(f,"[picture]\r\nfirst_person = %s\r\nfirst_person_fov = 106\r\n",on?"on":"off");fclose(f);
    assert(current_view()==on);
}
static void step(int state,int count) {
    ride=state;
    while(count--) {
        ms+=100;update(wnd,ms);update(wnd,ms+10);
        MSG msg; int down=0;
        while(PeekMessageW(&msg,wnd,WM_KEYDOWN,WM_KEYUP,PM_REMOVE)){
            assert(msg.wParam==VK_F7);
            if(msg.message==WM_KEYDOWN){
                assert((msg.lParam&(1L<<30))==0); changes++;down++;manual(!current_view());
            } else {assert(msg.message==WM_KEYUP);down--;}
        }
        assert(!down);
    }
}
static int hud_detached,rects,texts;
static float tx,ty,bw,bh,opacity;
static char label[64];
static vise_status_t VISE_CALL reg_hud(void *ctx,vise_hud_fn cb,void *user,vise_handle_t *out) {
    (void)ctx;(void)user;assert(cb==on_hud);out->id=33;return VISE_OK;
}
static vise_status_t VISE_CALL unreg_hud(void *ctx,vise_handle_t h) {
    (void)ctx;assert(h.id==33);hud_detached++;return VISE_OK;
}
static void VISE_CALL rect(void *ctx,float x,float y,float w,float h,float r,float g,float b,float a,float rounding) {
    (void)ctx;(void)b;(void)a;(void)rounding;
    if(!rects) {tx=x;ty=y;bw=w;bh=h;}
    else {assert(x>tx && y>ty && x+w<tx+bw && y+h<ty+bh);assert((notice&1)?r<g:r>g);}
    rects++;
}
static void VISE_CALL measure(void *ctx,vise_str_view_t s,float size,int32_t weight,float *w,float *h) {
    (void)ctx;assert(weight==VISE_TEXT_WEIGHT_SEMIBOLD); *w=size*.54f*s.len;*h=size;
}
static void VISE_CALL draw(void *ctx,float x,float y,vise_str_view_t s,float size,int32_t weight,float r,float g,float b,float a,int32_t align) {
    (void)r;(void)g;(void)b;assert(align==VISE_TEXT_ALIGN_LEFT);
    float w,h;measure(ctx,s,size,weight,&w,&h);
    assert(rects==2 && x>tx && y>ty && x+w<tx+bw && y+h<ty+bh);
    assert(s.len<sizeof(label));memcpy(label,s.data,s.len);label[s.len]=0;
    texts++;opacity=a;
}
static void check_hud(float w,float h,const char *expected,float alpha) {
    vise_draw_api_v1 d={.size=sizeof(d),.viewport_width=w,.viewport_height=h,.draw_rect=rect,.measure_text_px=measure,.draw_text_px=draw};
    rects=texts=0; on_hud(NULL,&d);
    if(!expected){assert(rects==0 && texts==0);return;}
    assert(rects==2 && texts==1 && !strcmp(label,expected) && opacity==alpha);
    assert(tx>w*.67 && ty>h*.75 && tx+bw<w && ty+bh<h);
    printf("%s, %.0fx%.0f at (%.0f,%.0f) alpha %.2f\n",label,w,h,tx,ty,opacity);
}
static void key(int down) {
    pg=down;ms+=16;on_tick(NULL,.016);
}
static void frames(int n) {while(n--) key(0);}
static void tap(int vk) {buttons[vk]=1;frames(1);buttons[vk]=0;frames(1);}
static void simulate(int hz) {
    pad_ok=1;
    follow=(Follow){.enabled=1};
    float dt=1.f/hz, last=0, yaw=0, peak=0, maxstep=0, left=0,right=0;
    for(int i=0;i<hz*7;i++) {
        /* Hold left, cross to right, release. Inject alternating stick noise. */
        float x=i<2*hz?-.91f:i<4*hz?.91f:0;
        x+=i%2?.04f:-.04f;
        float speed=smooth_look(dt,desired_heading(x),yaw);
        float delta=magnitude(speed-last);
        if(delta>maxstep) maxstep=delta;
        assert(delta<=2.35f*dt+.002f && magnitude(speed)<=.540001f);
        last=speed;
        yaw+=(-2.2f*speed-.32f*yaw)*dt;
        if(magnitude(yaw)>peak) peak=magnitude(yaw);
        if(i==2*hz-1) left=yaw;
        if(i==4*hz-1) right=yaw;
    }
    printf("Sim %d Hz: peak %.3f rad, max look step %.3f, rest %.3f rad\n",hz,peak,maxstep,yaw);
    assert(peak<.29f && left>.12f && right<-.12f && magnitude(yaw)<.025f);
    follow=(Follow){0};
}
static void test_features(void) {
    assert(!follow.enabled);
    key(1);key(0);assert(view.disabled);
    ms+=2100;tap(VK_NEXT);check_hud(1920,1080,NULL,0);
    assert(!follow.enabled && view.disabled && !key_mask());
    menu=1;tap(VK_END);key(1);key(0);assert(view.disabled && !follow.enabled);menu=0;
    paused=1;tap(VK_END);paused=0;assert(!follow.enabled);
    visible=0;tap(VK_END);visible=1;assert(!follow.enabled);
    ctrl=1;tap(VK_END);ctrl=0;assert(!follow.enabled);
    assert(!desired_heading(.179f) && desired_heading(1.f)==-MAX_YAW);
    simulate(21);simulate(23);simulate(24);simulate(27);simulate(30);simulate(60);simulate(90);
    buttons[VK_END]=1;frames(30);buttons[VK_END]=0;frames(1);
    assert(follow.enabled && view.disabled);
    check_hud(2560,1440,"Steer Look: ON",1);
    fakepad.Gamepad.sThumbLX=-30000;ride=0;manual(1);frames(20);assert(!writes);
    ride=1;manual(0);frames(30);assert(!writes);
    manual(1);frames(42);assert(writes>10 && heading>.12f);
    fakepad.Gamepad.sThumbLX=0;frames(170);assert(magnitude(heading)<.024f);
    int count=writes;
    fakepad.Gamepad.sThumbLX=4000;frames(30);assert(writes==count);
    assert(!follow.last && !follow.active);
    ms+=2000;fakepad.Gamepad.sThumbLX=30000;frames(1);
    assert(writes==count+1 && follow.speed>0 && follow.wait<ms);
    frames(59);assert(heading<-.13f);
    fakepad.Gamepad.sThumbLX=0;frames(160);assert(magnitude(heading)<.025f);
    count=writes;fakepad.Gamepad.sThumbLX=-30000;
    fakepad.Gamepad.sThumbRX=-9000;frames(6);fakepad.Gamepad.sThumbRX=0;frames(15);assert(writes==count);
    aim=1;frames(70);aim=0;cinema=1;frames(50);cinema=0;
    back=1;frames(50);back=0;paused=1;frames(50);paused=0;
    menu=1;frames(40);menu=0;gamecam=0;frames(50);gamecam=1;
    visible=0;frames(40);visible=1;heading=.83f;frames(75);assert(writes==count);
    heading=0;frames(70);assert(writes>count && heading>.12f);
    count=writes;tap(VK_END);assert(!follow.enabled);
    check_hud(1920,1080,"Steer Look: OFF",1);
    frames(35);assert(writes==count);
    heading=0;fake_connected=0;buttons['D']=1;tap(VK_END);frames(60);assert(heading<-.15f);
    buttons['D']=0;tap(VK_END);assert(!follow.enabled);
    heading=0;fail_cam=1;steer=1;tap(VK_END);frames(15);
    assert(!follow.enabled);fail_cam=0;steer=0;
    puts("PASS: immediate turn after straight, PgDn left to Tequila, controller steering, noisy reversal, manual look, focus, pause, on foot, third person, A/D, refused input.");
}
int main(void) {
    const vise_host_api_v1 h={.size=sizeof(h),.abi_major=VISE_ABI_MAJOR,.abi_minor=VISE_ABI_MINOR,.log=logger,.is_menu_open=mock_menu,.register_hud=reg_hud,.unregister_hud=unreg_hud,.register_tick=reg_cb,.unregister_tick=unreg_cb,.invoke_native=invoke};
    vise_plugin_info_v1 info={0};
    wchar_t path[MAX_PATH];assert(GetFullPathNameW(L"test-state",MAX_PATH,path,NULL));
    CreateDirectoryW(path,NULL);SetEnvironmentVariableW(L"LARP_DATA_DIR",path);
    wcscat(path,L"\\7952987A"); CreateDirectoryW(path,NULL);
    SetEnvironmentVariableW(L"LARP_FIRST_PERSON",NULL);
    wnd=CreateWindowW(L"STATIC",L"AutoDriveView offline",WS_OVERLAPPED,0,0,200,100,NULL,NULL,NULL,NULL);
    assert(wnd);
    assert(vise_plugin_init(&h,&info)==VISE_OK && view.tick.id==22);
    manual(0);step(0,16);assert(!changes && calls==32);
    step(1,1);step(0,6);assert(!changes);
    step(1,12);assert(current_view()==1 && changes==1);
    step(0,2);step(1,7);assert(changes==1);
    step(-1,5);step(-2,5);step(-3,5);assert(changes==1);
    step(0,10);assert(current_view()==0 && changes==2);
    step(1,10);assert(changes==3);manual(0);step(1,15);assert(changes==3);
    step(0,9);assert(current_view()==0 && changes==3);
    visible=0;step(1,12);assert(changes==3);visible=1;step(1,10);assert(changes==4 && current_view()==1);
    step(0,10);assert(changes==5 && current_view()==0);
    manual(1);step(1,9);assert(changes==5);step(0,10);assert(changes==6);
    vise_plugin_shutdown(&h);assert(detached==1);
    assert(vise_plugin_init(&h,&info)==VISE_OK);step(1,14);assert(changes==7 && current_view()==1);
    vise_plugin_shutdown(&h);
    assert(vise_plugin_init(&h,&info)==VISE_OK);step(0,18);assert(changes==8 && current_view()==0);
    assert(!view.disabled && view.hud.id==33);check_hud(1920,1080,NULL,0);
    ctrl=1;key(1);ctrl=0;key(1);key(0);assert(!view.disabled);
    visible=0;key(1);visible=1;key(1);key(0);assert(!view.disabled);
    int before=calls;
    key(1);assert(view.disabled);check_hud(1920,1080,"Auto View: OFF",1);
    for(int i=0;i<100;i++) key(1);
    assert(view.disabled);ms+=280;check_hud(3840,2160,"Auto View: OFF",.5f);
    ms+=120;check_hud(1920,1080,NULL,0);key(0);
    step(1,18);assert(calls==before && changes==8 && !current_view());
    manual(1);step(0,18);assert(calls==before && changes==8 && current_view());
    key(1);assert(!view.disabled);check_hud(3440,1440,"Auto View: ON",1);
    key(0);step(0,15);assert(changes==9 && !current_view());
    key(1);key(0);assert(view.disabled);check_hud(1280,720,"Auto View: OFF",1);
    key(1);key(0);check_hud(3840,2160,"Auto View: ON",1);
    key(1);key(0);assert(view.disabled);vise_plugin_shutdown(&h);assert(detached==3 && hud_detached==3);
    assert(vise_plugin_init(&h,&info)==VISE_OK && !view.disabled);check_hud(1920,1080,NULL,0);
    test_features();
    vise_plugin_shutdown(&h);assert(detached==4 && hud_detached==4);
    puts("PASS: PgUp, hold, modifiers, focus, disabled manual control, resync, English HUD, fade, rapid toggles, restart.");
    DestroyWindow(wnd);
    puts("PASS: tick throttle, foot / vehicle, brief fluctuations, errors, manual view, background, start in vehicle, restart on foot, F7 window messages, settings, shutdown.");
    return 0;
}
