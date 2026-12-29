/* AutoDriveView 1.3.0 | Tequila Native + VISE 1.1
   Tequila handles Page Down via the bundled trainer.ini. VISE handles camera queries. No memory patches, input hooks, or worker threads.
   The native renderer saves its own F7 preference to [picture] first_person. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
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
#define GAME_PAUSED UINT64_C(0x720E1FEEB8C2F549)
#define GAME_CAM UINT64_C(0xB7CB1BED799F158E)
#define AIM_CAM UINT64_C(0x46F61F889670BA90)
#define CINEMA_CAM UINT64_C(0xCE552407408387F8)
#define LOOK_BACK UINT64_C(0x02FB2A5D701F2DB0)
#define PAD_NORMAL UINT64_C(0xACD84A9C13C36472)
#define CAM_YAW UINT64_C(0xFB7667553B540AC9)
#define SET_CONTROL UINT64_C(0x045C4FA1175DA798)
#define VEH_MOVE_LR 0xF1E2852Cu
#define LOOK_LR 0xA987235Fu
#define LOOK_UD 0xD2047988u
#define MAX_YAW 0.2617994f /* 15 degree target */
typedef struct {
    int enabled, active, in_car, first, reported, moved, errors;
    float goal, speed;
    uint64_t poll, last, wait;
} Follow;
static Follow follow;
static int run_native(uint64_t hash,vise_native_ctx_v1 *c) {
    c->size=sizeof(*c);
    return view.host->invoke_native(view.host->ctx,hash,c)==VISE_OK;
}
static int native_bool(uint64_t hash,int fallback) {
    vise_native_ctx_v1 c={0};
    return run_native(hash,&c) && c.return_count ? (uint32_t)c.returns[0]!=0 : fallback;
}
static float magnitude(float v) {return v<0?-v:v;}
static uint32_t bits(float v) {uint32_t b;memcpy(&b,&v,4);return b;}
static int read_float(uint64_t hash,uint32_t axis,float limit,float *result) {
    vise_native_ctx_v1 c={.arg_count=axis?2:0,.args={0,axis}};
    if(!run_native(hash,&c) || !c.return_count) return 0;
    uint32_t b=(uint32_t)c.returns[0];
    float f;memcpy(&f,&b,4);
    if(!(f>=-limit && f<=limit)) return 0;
    *result=f;return 1;
}
static float axis_value(uint32_t axis) {
    float f=0;
    read_float(PAD_NORMAL,axis,1.1f,&f);
    return f;
}
enum Status { AUTO_OFF,AUTO_ON,STEER_OFF,STEER_ON,STEER_ERROR };
static const char *const labels[]={
    "Auto View: OFF","Auto View: ON","Steer Look: OFF","Steer Look: ON","Steer unavailable"
};
static volatile LONG64 notice;
static void render_notice(const vise_draw_api_v1 *d,uint64_t now) {
    uint64_t state=(uint64_t)InterlockedCompareExchange64(&notice,0,0);
    uint64_t end=state>>4;
    if(end<=now || !d || d->size<offsetof(vise_draw_api_v1,measure_text_px)+sizeof(void*) ||
       !d->draw_rect || !d->draw_text_px || !d->measure_text_px) return;
    unsigned status=(unsigned)(state&15);
    if(status>=sizeof(labels)/sizeof(labels[0])) return;
    int on=status<=STEER_ON && (status&1);
    float vw=d->viewport_width,vh=d->viewport_height;
    if(!(vw>=320 && vh>=200)) return;
    float scale=vh/1080.f;
    if(scale>vw/1920.f) scale=vw/1920.f;
    if(scale<0.78f) scale=0.78f;
    if(scale>2.5f) scale=2.5f;
    float alpha=end-now>=240 ? 1.f : (float)(end-now)/240.f;
    vise_str_view_t text=strv(labels[status]);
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
static void show_status(uint64_t now,enum Status status) {
    InterlockedExchange64(&notice,(LONG64)(((now+2000)<<4) | (unsigned)status));
    char line[80]="AutoDriveView: ";
    strcat(line,labels[status]);
    note(line);
}
static int menu_open(void) {
    int32_t open=0;
    return view.host->is_menu_open && view.host->is_menu_open(view.host->ctx,&open)==VISE_OK && open;
}
static int key_mask(void) {
    return pressed(VK_PRIOR) | (pressed(VK_END)<<1);
}
static XINPUT_STATE pad;
static int pad_ok;
static void sample_pad(void) {
    pad_ok=XInputGetState(0,&pad)==ERROR_SUCCESS;
    if(!pad_ok) memset(&pad,0,sizeof(pad));
}
static int menu_button(void) {
    return pressed(VK_ESCAPE) || (pad.Gamepad.wButtons & XINPUT_GAMEPAD_START)!=0;
}
static int modified(void) {
    return pressed(VK_SHIFT)||pressed(VK_CONTROL)||pressed(VK_MENU)||pressed(VK_LWIN)||pressed(VK_RWIN);
}
static void check_toggle(uint64_t now) {
    int down=key_mask(),edge=down & ~view.held;
    view.held=down;
    if(!edge || !game_window(GetForegroundWindow()) || modified() || menu_open()) return;
    if(native_bool(GAME_PAUSED,0)) return;
    if(edge&1) {
        view.disabled=!view.disabled;
        view.settled=view.candidate=view.expected=-1;
        view.next=view.retry_at=view.confirm_at=0;
        view.errors=view.read_errors=0;
        show_status(now,view.disabled?AUTO_OFF:AUTO_ON);
    }
    if(edge&2) {
        follow=(Follow){.enabled=!follow.enabled};
        show_status(now,follow.enabled?STEER_ON:STEER_OFF);
        if(follow.enabled) note(pad_ok?"AutoDriveView: input Xbox slot 0":"AutoDriveView: input game axis");
    }
}
static float clamp(float v,float bound) {
    return v>bound?bound:(v< -bound?-bound:v);
}
static void yield_camera(uint64_t now,unsigned ms) {
    follow.active=0;follow.last=0;follow.goal=follow.speed=0;follow.wait=now+ms;
}
static int send_look(float amount) {
    /* Only request horizontal look for the following frame. The game handles
       rotation, pitch, animation and camera smoothing at its own cadence. */
    vise_native_ctx_v1 c={.arg_count=3,.args={0,LOOK_LR,bits(amount)}};
    return run_native(SET_CONTROL,&c) && (!c.return_count || (uint32_t)c.returns[0]!=0);
}
static float desired_heading(float axis) {
    float m=magnitude(clamp(axis,1.f));
    if(m<=.18f) return 0;
    float t=(m-.18f)/.82f;
    return (axis<0?MAX_YAW:-MAX_YAW)*t*t*(2.f-t);
}
static float smooth_look(float dt,float target,float yaw) {
    /* Steer in quickly. Keep a slightly longer release so neutral feels soft. */
    float t=dt/(dt+(target==0.f?.145f:.095f));
    follow.goal+=(target-follow.goal)*t;
    float error=yaw-follow.goal;
    /* Horizontal pad input is positive to the right, game yaw to the left.
       Ease off approaching the target and limit acceleration even at 20 Hz. */
    /* With no physical pad, stay below the manual-look detector threshold. */
    float want=clamp(error*3.35f,pad_ok?.54f:.38f);
    if(magnitude(error)<.012f) want=0;
    if((yaw>MAX_YAW && want<0) || (yaw< -MAX_YAW && want>0)) want=0;
    /* Leave room for the next input frame and the release ramp when
       approaching an angle. Avoid braking hard on a direction change. */
    if(want*follow.speed>0.f) {
        float room=magnitude(error)-magnitude(follow.speed)*.130f;
        want=room>0.f?clamp(want,room*4.15f):0.f;
    }
    float dv=(want-follow.speed)*dt/(dt+.065f);
    follow.speed+=clamp(dv,dt*2.35f);
    if(!target && magnitude(follow.goal)<.01f && magnitude(yaw)<.022f &&
       magnitude(follow.speed)<.004f) follow.speed=follow.goal=0;
    return follow.speed;
}
static void follow_tick(uint64_t now) {
    if(!follow.enabled) return;
    if(!game_window(GetForegroundWindow()) || menu_open() || pressed(VK_F7) || menu_button()) {
        yield_camera(now,300);follow.poll=0;return;
    }
    if(now>=follow.poll) {
        follow.poll=now+100;
        follow.in_car=vehicle_state()==1;
        follow.first=follow.in_car && current_view()==1;
    }
    if(!follow.first || !follow.in_car) {yield_camera(now,100);return;}
    if(now<follow.wait) return;
    float axis=pad_ok?pad.Gamepad.sThumbLX/32768.f:axis_value(VEH_MOVE_LR);
    int keys=pressed('D')-pressed('A');
    if(magnitude(axis)<.18f && keys) axis=(float)keys;
    float target=desired_heading(axis);
    /* An idle straight is not a missed frame. Start the next turn immediately. */
    if(!follow.active && target==0) {follow.last=0;return;}
    if(native_bool(GAME_PAUSED,0) || !native_bool(GAME_CAM,0) || native_bool(AIM_CAM,1)
       || native_bool(CINEMA_CAM,1) || native_bool(LOOK_BACK,1)) {
        yield_camera(now,220);return;
    }
    /* Physical right stick never includes our own simulated look. */
    int manual=pad_ok?(magnitude((float)pad.Gamepad.sThumbRX)>7200 ||
                       magnitude((float)pad.Gamepad.sThumbRY)>7200):
                      (magnitude(axis_value(LOOK_LR))>.42f || magnitude(axis_value(LOOK_UD))>.14f);
    if(manual || pressed(VK_RBUTTON) || pressed(VK_MBUTTON) || pressed('C') ||
       pressed('I') || pressed('J') || pressed('K') || pressed('L')) {
        yield_camera(now,550);return;
    }
    float yaw;
    if(!read_float(CAM_YAW,0,3.142f,&yaw)) {yield_camera(now,200);return;}
    if(magnitude(yaw)>.65f || (!follow.active && magnitude(yaw)>.23f)) {
        yield_camera(now,240);return;
    }
    float dt=follow.last && now>follow.last?(float)(now-follow.last)*.001f:.030f;
    if(dt>.16f) {yield_camera(now,100);return;}
    if(dt>.055f) dt=.055f;
    float speed=smooth_look(dt,target,yaw);
    follow.active=target!=0 || follow.goal!=0 || speed!=0;
    follow.last=follow.active?now:0;
    if(magnitude(speed)<.004f) return;
    if(!send_look(speed)) {
        if(++follow.errors>=8) {
            follow.enabled=0;note("AutoDriveView: game refused horizontal look");
            show_status(now,STEER_ERROR);
        }
        return;
    }
    follow.errors=0;
    if(!follow.reported) {
        note("AutoDriveView: steering detected; horizontal look requested");
        follow.reported=1;
    }
    if(magnitude(yaw)>.04f && !follow.moved) {
        note("AutoDriveView: observed relative yaw above 2 degrees");
        follow.moved=1;
    }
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
    if((follow.enabled || pressed(VK_END)) && game_window(GetForegroundWindow())) sample_pad();
    check_toggle(now);
    follow_tick(now);
    if(!view.disabled && now>=view.next) update(GetForegroundWindow(),now);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *h,vise_plugin_info_v1 *info) {
    if(!vise_host_compatible(h)) return VISE_ERR_ABI_MISMATCH;
    if(!info || !h->register_tick || !h->unregister_tick || !h->invoke_native || !h->log) return VISE_ERR_INVALID_ARG;
    if(view.host) return VISE_ERR_ALREADY_REGISTERED;
    *info=(vise_plugin_info_v1){sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,strv("AutoDriveView"),strv("1.3.0"),strv("Local")};
    view=(View){.host=h,.settled=-1,.candidate=-1,.expected=-1};
    if(!native_path() || GetEnvironmentVariableW(L"LARP_FIRST_PERSON",NULL,0)) {
        note("AutoDriveView: idle (not Tequila Native, or camera forced by environment)");
        return VISE_OK;
    }
    vise_status_t st=h->register_tick(h->ctx,on_tick,NULL,&view.tick);
    if(st!=VISE_OK) {view.host=NULL;return st;}
    view.held=key_mask();
    if(!h->register_hud || !h->unregister_hud || h->register_hud(h->ctx,on_hud,NULL,&view.hud)!=VISE_OK) {
        view.hud=(vise_handle_t){0};
        note("AutoDriveView: VISE HUD unavailable; status will be logged only");
    }
    note("AutoDriveView: Tequila Native ready 1.3.0 (PgUp Auto View ON, End Steer Look OFF)");
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *h) {
    if(h && view.host==h && vise_handle_valid(view.tick)) h->unregister_tick(h->ctx,view.tick);
    if(h && view.host==h && vise_handle_valid(view.hud)) h->unregister_hud(h->ctx,view.hud);
    InterlockedExchange64(&notice,0);
    follow=(Follow){0};pad_ok=0;
    view=(View){0};
}
