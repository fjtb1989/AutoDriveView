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
static int pg, ctrl;
static HWND wnd;
static uint64_t ms=1;
static SHORT fake_key(int code) {
    return ((code==VK_PRIOR && pg) || (code==VK_CONTROL && ctrl)) ? (SHORT)0x8000 : 0;
}
#define GetAsyncKeyState fake_key
#define GetForegroundWindow() wnd
#define GetTickCount64() ms
static int visible=1;
static BOOL visible_test(HWND w) {return w!=NULL && visible;}
#define GetModuleFileNameW fake_exe
#define IsWindowVisible visible_test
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
static vise_status_t VISE_CALL invoke(void *ctx,uint64_t hash,vise_native_ctx_v1 *c) {
    (void)ctx; calls++; assert(c->size==sizeof(*c));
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
    else {assert(x>tx && y>ty && x+w<tx+bw && y+h<ty+bh);assert(view.disabled?r>g:r<g);}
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
int main(void) {
    const vise_host_api_v1 h={.size=sizeof(h),.abi_major=VISE_ABI_MAJOR,.abi_minor=VISE_ABI_MINOR,.log=logger,.register_hud=reg_hud,.unregister_hud=unreg_hud,.register_tick=reg_cb,.unregister_tick=unreg_cb,.invoke_native=invoke};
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
    vise_plugin_shutdown(&h);assert(detached==4 && hud_detached==4);
    puts("PASS: PgUp, hold, modifiers, focus, disabled manual control, resync, English HUD, fade, rapid toggles, restart.");
    DestroyWindow(wnd);
    puts("PASS: tick throttle, foot / vehicle, brief fluctuations, errors, manual view, background, start in vehicle, restart on foot, F7 window messages, settings, shutdown.");
    return 0;
}
