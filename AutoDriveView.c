/* AutoDriveView 1.1 | Tequila Native + VISE 1.1
   VISE handles all game queries. No memory patches, input hooks, or worker threads.
   The native renderer saves its own F7 preference to [picture] first_person. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#include <vise.h>

#define PED_ID UINT64_C(0x6471F11FF69D8A77)
#define RIDING UINT64_C(0xE2DA35F466854298)
#define POLL_MS 100
#define PATH_CAP 1024
typedef struct {
    const vise_host_api_v1 *host;
    vise_handle_t tick, hud;
    int disabled, held;
    wchar_t ini[PATH_CAP];
    int settled, candidate, expected;
    uint64_t next, since, retry_at, confirm_at;
    unsigned errors, read_errors;
} View;
static View view;
static vise_str_view_t strv(const char *s) { return (vise_str_view_t){s,strlen(s)}; }
static void note(const char *s) { view.host->log(view.host->ctx,VISE_LOG_INFO,strv(s)); }
static int native_path(void) {
    wchar_t path[PATH_CAP];
    const wchar_t suffix[]=L"\\native\\tequila.exe";
    DWORD len=GetModuleFileNameW(NULL,path,PATH_CAP);
    if(len>=PATH_CAP || len<=wcslen(suffix) || _wcsicmp(path+len-wcslen(suffix),suffix)) return 0;
    path[len-wcslen(suffix)]=0;
    DWORD n=GetEnvironmentVariableW(L"LARP_DATA_DIR",view.ini,PATH_CAP);
    if(n>=PATH_CAP) return 0;
    if(!n) {
        if(wcslen(path)+6>=PATH_CAP) return 0;
        wcscpy(view.ini,path);
        wcscat(view.ini,L"\\data");
    }
    const wchar_t tail[]=L"\\7952987A\\settings.ini";
    if(wcslen(view.ini)+wcslen(tail)>=PATH_CAP) return 0;
    wcscat(view.ini,tail);
    return 1;
}
static int current_view(void) {
    wchar_t s[32];
    if(GetFileAttributesW(view.ini)==INVALID_FILE_ATTRIBUTES) return -1;
    GetPrivateProfileStringW(L"picture",L"first_person",L"default",s,32,view.ini);
    if(!_wcsicmp(s,L"on") || !_wcsicmp(s,L"true") || !wcscmp(s,L"1")) return 1;
    if(!_wcsicmp(s,L"off") || !_wcsicmp(s,L"default") || !_wcsicmp(s,L"false") || !wcscmp(s,L"0")) return 0;
    return -1;
}
static int vehicle_state(void) {
    const vise_host_api_v1 *h=view.host;
    vise_native_ctx_v1 ped={.size=sizeof(ped)};
    if(h->invoke_native(h->ctx,PED_ID,&ped)!=VISE_OK || ped.return_count<2 ||
       !(ped.returns[0]|ped.returns[1])) return -1;
    /* VISE carries the ped in two cells. Exclude the walk-up/entering animation. */
    vise_native_ctx_v1 q={.size=sizeof(q),.arg_count=5,.args={ped.returns[0],ped.returns[1],0,0,0}};
    if(h->invoke_native(h->ctx,RIDING,&q)!=VISE_OK || q.return_count<1) return -1;
    return (uint32_t)q.returns[0]!=0;
}
static int game_window(HWND w) {
    DWORD pid=0;
    return w && GetWindowThreadProcessId(w,&pid) && pid==GetCurrentProcessId()
      && IsWindowVisible(w) && !IsIconic(w) && GetAncestor(w,GA_ROOTOWNER)==w;
}
/* Tick publishes both the deadline and the ON bit together to the HUD. */
static volatile LONG64 notice;
static void render_notice(const vise_draw_api_v1 *d,uint64_t now) {
    uint64_t state=(uint64_t)InterlockedCompareExchange64(&notice,0,0);
    uint64_t end=state>>1;
    if(end<=now || !d || d->size<offsetof(vise_draw_api_v1,measure_text_px)+sizeof(void*) ||
       !d->draw_rect || !d->draw_text_px || !d->measure_text_px) return;
    int on=(int)(state&1);
    float vw=d->viewport_width,vh=d->viewport_height;
    if(!(vw>=320 && vh>=200)) return;
    float scale=vh/1080.f;
    if(scale>vw/1920.f) scale=vw/1920.f;
    if(scale<0.78f) scale=0.78f;
    if(scale>2.5f) scale=2.5f;
    float alpha=end-now>=240 ? 1.f : (float)(end-now)/240.f;
    vise_str_view_t text=strv(on?"Auto View: ON":"Auto View: OFF");
    const int weight=VISE_TEXT_WEIGHT_SEMIBOLD;
    float size=19*scale,tw=0,th=0;
    d->measure_text_px(d->ctx,text,size,weight,&tw,&th);
    if(!(tw>0 && th>0)) {tw=146*scale; th=size;}
    float width=tw+60*scale,height=th+24*scale;
    float x=vw-width-36*scale,y=vh-height-36*scale;
    d->draw_rect(d->ctx,x,y,width,height,.045f,.061f,.09f,.90f*alpha,11*scale);
    d->draw_rect(d->ctx,x+18*scale,y+height/2-5*scale,10*scale,10*scale,
                 on?.23f:1.f,on?.92f:.63f,on?.63f:.24f,alpha,5*scale);
    d->draw_text_px(d->ctx,x+40*scale,y+12*scale,text,size,weight,1,1,1,alpha,VISE_TEXT_ALIGN_LEFT);
}
static void VISE_CALL on_hud(void *user,const vise_draw_api_v1 *d) {
    (void)user;
    render_notice(d,GetTickCount64());
}
static int pressed(int vk) {return (GetAsyncKeyState(vk)&0x8000)!=0;}
static void check_toggle(uint64_t now) {
    int down=pressed(VK_PRIOR);
    if(down==view.held) return;
    view.held=down;
    if(!down || !game_window(GetForegroundWindow()) || pressed(VK_SHIFT) || pressed(VK_CONTROL)
       || pressed(VK_MENU) || pressed(VK_LWIN) || pressed(VK_RWIN)) return;
    view.disabled=!view.disabled;
    view.settled=view.candidate=view.expected=-1;
    view.next=view.retry_at=view.confirm_at=0;
    view.errors=view.read_errors=0;
    InterlockedExchange64(&notice,(LONG64)(((now+2000)<<1) | !view.disabled));
    note(view.disabled?"AutoDriveView: Auto View: OFF":"AutoDriveView: Auto View: ON");
}
static void update(HWND w, uint64_t now) {
    if(view.disabled || now<view.next) return;
    view.next=now+POLL_MS;
    if(!game_window(w)) {view.candidate=-1;return;}
    if(view.expected!=-1 && now>=view.confirm_at) {
        if(current_view()==view.expected)
            note(view.expected?"AutoDriveView: first person confirmed":"AutoDriveView: third person confirmed");
        else note("AutoDriveView: camera setting not confirmed; leaving manual control intact");
        view.expected=-1;
    }
    int in=vehicle_state();
    if(in<0) {
        if(++view.errors==50) note("AutoDriveView: waiting for an active player");
        view.candidate=-1; return;
    }
    view.errors=0;
    if(in!=view.candidate) {view.candidate=in;view.since=now;return;}
    if(view.settled==in || now<view.retry_at) return;
    /* Ignore transient changes while loading, changing seats or exiting. */
    unsigned delay=view.settled<0?900u:(in?100u:200u);
    if(now-view.since<delay) return;
    int fp=current_view();
    if(fp<0) {
        if(!view.read_errors++) note("AutoDriveView: no readable first_person setting; waiting");
        view.retry_at=now+1200; return;
    }
    view.read_errors=0;
    if(fp!=in) {
        if(!game_window(w) || (GetAsyncKeyState(VK_F7)&0x8000)) return;
        /* Send the renderer's local command only to its own foreground window. */
        LPARAM key=1 | ((LPARAM)MapVirtualKeyW(VK_F7,MAPVK_VK_TO_VSC)<<16);
        if(!PostMessageW(w,WM_KEYDOWN,VK_F7,key)) {view.retry_at=now+500;return;}
        PostMessageW(w,WM_KEYUP,VK_F7,key|((LPARAM)3<<30));
        view.expected=in;view.confirm_at=now+500;
        view.retry_at=now+550;
        note(in?"AutoDriveView: vehicle -> first person":"AutoDriveView: on foot -> third person");
    } else if(view.settled<0) note(in?"AutoDriveView: started in vehicle":"AutoDriveView: started on foot");
    view.settled=in;
}
static void VISE_CALL on_tick(void *user,double dt) {
    (void)user;(void)dt;
    uint64_t now=GetTickCount64();
    check_toggle(now);
    if(!view.disabled && now>=view.next) update(GetForegroundWindow(),now);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *h,vise_plugin_info_v1 *info) {
    if(!vise_host_compatible(h)) return VISE_ERR_ABI_MISMATCH;
    if(!info || !h->register_tick || !h->unregister_tick || !h->invoke_native || !h->log) return VISE_ERR_INVALID_ARG;
    if(view.host) return VISE_ERR_ALREADY_REGISTERED;
    *info=(vise_plugin_info_v1){sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,strv("AutoDriveView"),strv("1.1.0"),strv("Local")};
    view=(View){.host=h,.settled=-1,.candidate=-1,.expected=-1};
    if(!native_path() || GetEnvironmentVariableW(L"LARP_FIRST_PERSON",NULL,0)) {
        note("AutoDriveView: idle (not Tequila Native, or camera forced by environment)");
        return VISE_OK;
    }
    vise_status_t st=h->register_tick(h->ctx,on_tick,NULL,&view.tick);
    if(st!=VISE_OK) {view.host=NULL;return st;}
    view.held=pressed(VK_PRIOR);
    if(!h->register_hud || !h->unregister_hud || h->register_hud(h->ctx,on_hud,NULL,&view.hud)!=VISE_OK) {
        view.hud=(vise_handle_t){0};
        note("AutoDriveView: VISE HUD unavailable; status will be logged only");
    }
    note("AutoDriveView: Tequila Native ready (PgUp, Auto View: ON)");
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *h) {
    if(h && view.host==h && vise_handle_valid(view.tick)) h->unregister_tick(h->ctx,view.tick);
    if(h && view.host==h && vise_handle_valid(view.hud)) h->unregister_hud(h->ctx,view.hud);
    InterlockedExchange64(&notice,0);
    view=(View){0};
}
