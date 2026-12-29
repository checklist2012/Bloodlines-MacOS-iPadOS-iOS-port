// Console Pause Fix 1.1.0, the Unofficial Patch's loader plugin, redone as instruction
// replacements at its four hook sites, which are the same in the port's engine and GameUI
// (native/modules/engine and native/modules/GameUI). Opening the console pauses the game
// with "setpause"; closing it with X or ~ only hid the dialog, so the game stayed paused
// without input. These wrappers remember who owned the pause when the console opened and,
// when it closes, undo only the console's own pause and go back to the menu or the game it
// came from. Ordinary pause, a script's pause and an open menu are kept. The console's
// Minimize button and its title menu entry are hidden.
//
// Each wrapper replaces the first instruction of its routine, calls the rest of the
// original (a global proc named ..._Orig in the replacement) and returns for it.
#include <stdint.h>
#include <stdlib.h>
#include "bl_combat_defaults.h"
#include "bl_combat_input.h"
#include "bl_combat_recovery.h"
#include "bl_discipline_input.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "bl_vm.h"
#include "bl_input.h"
#include "bl_cocoa.h"
#include "llasm_cpu.h"

extern char engine_ShowConsoleOrig[], engine_ClientCmdOrig[], engine_HideGameUI[], GameUI_FrameVisibleOrig[],
    GameUI_HideUIOrig[], GameUI_Globals[], GameUI_Frame_SetMinimizeButtonVisible[];

static uint32_t u32_at(uint32_t guest) { return *(const uint32_t *)bl_g2h(guest); }

static uint32_t pop(_cpu *cpu)
{
    uint32_t v = *(const uint32_t *)REG2PTR(esp);
    esp += 4;
    return v;
}

// Engine globals, from the labels the engine hook pushes: the IGameUI pointer
// (0x213064A4), the console dialog's handle (0x213064A8: in use at +4, panel at +8), the
// engine time (0x20314890, a double) and three pause states (0x20B43788, 0x20B4378C: a
// count the console's open adds to, 0x212B0758).
static struct { uint32_t gameui, console, time, pause_on, pause_count, paused; } eng;
// GameUI's globals at 0x1006C330: the engine client (IVEngineClient) and, at +8, the
// game menu panel.
static uint32_t ui;

// The console's session, from its opening to its closing.
static int in_show, open_before, tracking, menu_open, console_pause, prior_pause, reopening;
static uint32_t panel_at_open;
static double time_at_open;
static char level_at_open[128];
// Direct combat input is queued on the guest main thread by the platform
// input layer and dispatched at present, never from a UIKit callback. Only
// mouse-look gameplay routes here; ordinary UI clicks retain Win32 routing.
static struct bl_combat_button combat[2];
static struct bl_recovery_button recovery[3];
static struct bl_discipline_input discipline_input = {0, -1};
int bl_client_selected_discipline(void *cpu);
extern char client_CombatBitsOrig[], client_CombatIgnore[];
static int recovery_enabled(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        const char *opt = getenv("BL_COMBAT_RECOVERY");
        enabled = !opt || strcmp(opt, "0");
    }
    return enabled;
}
static int combat_capture, combat_ready, combat_world;
int bl_dialog_active(void);
float bl_dialog_focus(void);
static int combat_enabled(void)
{
    const char *opt = getenv("BL_DIRECT_COMBAT");
    return !recovery_enabled() && opt && !strcmp(opt,"1");
}
// Selected disciplines use the native explicit command by default. When
// nothing is selected, or this compatibility route is disabled, keep attack2.
static int discipline_command_mode(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        const char *opt = getenv("BL_DISCIPLINE_COMMAND");
        enabled = !opt || strcmp(opt, "0");
    }
    return enabled;
}
static int combat_eligible(void)
{
    return combat_ready && combat_capture && combat_world && combat_enabled() &&
           !bl_dialog_active() && bl_dialog_focus() <= 0;
}
int bl_combat_gameplay_active(void)
{
    return combat_capture && combat_world && !bl_dialog_active() && bl_dialog_focus() <= 0;
}

extern char client_MouseActivateOrig[], client_MouseDeactivateOrig[],
    client_InventoryOpenOrig[], client_InventoryCloseOrig[],
    client_MouseAccumulateOrig[], client_MouseApplyOrig[], client_MouseFilterOrig[], client_InventorySectionCount[];
static int reset_mouse_filter;

void bl_client_MouseActivate(_cpu *cpu)
{
    uint32_t self = ecx;
    bl_call_guest(cpu, bl_h2g(client_MouseActivateOrig), BL_THISCALL, self, 0, NULL);
    bl_input_game_mouse(u32_at(self + 0x28) != 0);
}

void bl_client_MouseDeactivate(_cpu *cpu)
{
    uint32_t self = ecx;
    bl_input_game_mouse(0);
    reset_mouse_filter = 1;
    bl_combat_capture(0);
    bl_call_guest(cpu, bl_h2g(client_MouseDeactivateOrig), BL_THISCALL, self, 0, NULL);
}

static void clear_client_mouse(uint32_t self)
{
    reset_mouse_filter = 1;
    *(uint32_t *)bl_g2h(self + 0x54) = 0;
    *(uint32_t *)bl_g2h(self + 0x58) = 0;
}

void bl_client_MouseAccumulate(_cpu *cpu)
{
    uint32_t self = ecx;
    if (!bl_input_mouse_look_active()) { clear_client_mouse(self); return; }
    bl_call_guest(cpu, bl_h2g(client_MouseAccumulateOrig), BL_THISCALL, self, 0, NULL);
}

void bl_client_MouseApply(_cpu *cpu)
{
    uint32_t self = ecx, arg = u32_at(esp + 4);
    // Absolute cursor motion belongs to the inventory, not the player camera.
    if (!bl_input_mouse_look_active()) { clear_client_mouse(self); return; }
    bl_call_guest(cpu, bl_h2g(client_MouseApplyOrig), BL_THISCALL, self, 1, &arg);
}

// Discard the previous smoothing sample after transitioning out of a UI.
void bl_client_MouseFilter(_cpu *cpu)
{
    uint32_t args[6];
    memcpy(args, bl_g2h(esp + 4), sizeof args);
    if (reset_mouse_filter) {
        *(uint32_t *)bl_g2h(args[2]) = 0;
        *(uint32_t *)bl_g2h(args[3]) = 0;
        reset_mouse_filter = 0;
    }
    bl_call_guest(cpu, bl_h2g(client_MouseFilterOrig), BL_STDCALL, 0, 6, args);
}

void bl_client_InventoryOpen(_cpu *cpu)
{
    uint32_t self = ecx, arg = u32_at(esp + 4);
    bl_input_inventory(1);
    reset_mouse_filter = 1;
    bl_cocoa_capture_mouse(0);
    bl_combat_capture(0);
    bl_call_guest(cpu, bl_h2g(client_InventoryOpenOrig), BL_THISCALL, self, 1, &arg);
    int open = *(const uint8_t *)bl_g2h(self + 0x4d8);
    bl_input_inventory(open);
    static unsigned reports;
    if (open && bl_input_trace() && reports++ < 12) {
        uint32_t sections = bl_call_guest(cpu, bl_h2g(client_InventorySectionCount), BL_CDECL, 0, 0, NULL);
        fprintf(stderr, "[inventory] client opened; sections=%u\n", sections);
    }
}

void bl_client_InventoryClose(_cpu *cpu)
{
    uint32_t self = ecx;
    bl_call_guest(cpu, bl_h2g(client_InventoryCloseOrig), BL_THISCALL, self, 0, NULL);
    bl_input_inventory(0);
}

static int recovery_eligible(void)
{
    return recovery_enabled() && combat_capture && combat_world &&
           !bl_dialog_active() && bl_dialog_focus() <= 0;
}

void bl_combat_feed(int down)
{
    bl_recovery_edge(&recovery[2], down, recovery_eligible());
}

void bl_client_CombatBits(_cpu *cpu)
{
    uint32_t self = ecx, reset = *(const uint32_t *)bl_g2h(esp + 4);
    static uint32_t mask_addr;
    static unsigned calls, reports;
    if (bl_input_trace() && !calls++) fprintf(stderr, "[combat] usercmd bridge active\n");
    int eligible = reset && recovery_eligible();
    int discipline_ok = reset && discipline_command_mode() && combat_ready && bl_combat_gameplay_active();
    uint32_t blocked = 0;
    if (eligible || discipline_ok) {
        // The original clears this mask when consuming input, so read it first.
        if (!mask_addr)
            mask_addr = bl_call_guest(cpu, bl_h2g(client_CombatIgnore), BL_CDECL, 0, 0, NULL);
        if (!mask_addr) eligible = discipline_ok = 0;
        else blocked = u32_at(mask_addr);
    }
    uint32_t original = bl_call_guest(cpu, bl_h2g(client_CombatBitsOrig), BL_THISCALL, self, 1, &reset);
    uint32_t bits = original;
    if (reset) {
        static const uint32_t press[] = {1, 0x800, 0x400000};
        static const uint32_t release[] = {0x800000, 0x1000000, 0};
        int requested = 0;
        for (int i = 0; i < 3; i++) {
            requested |= recovery[i].held || recovery[i].pending || recovery[i].forwarded;
            bits = bl_recovery_sample(&recovery[i], bits, blocked, press[i], release[i], eligible);
        }
        // Use the accepted command bit, not raw platform clicks. This preserves
        // custom bindings and suppression by the original game's input mask.
        int id = -1;
        int route = discipline_ok && !(blocked & BL_DISCIPLINE_PRESS);
        if (route && (bits & BL_DISCIPLINE_PRESS) && !discipline_input.held)
            id = bl_client_selected_discipline(cpu);
        bits = bl_discipline_sample(&discipline_input, bits, id, route);
        if (requested && bl_input_trace() && (bits != original || reports++ < 16))
            fprintf(stderr, "[combat] usercmd original=%08x result=%08x blocked=%08x eligible=%d\n",
                    original, bits, blocked, eligible);
    }
    eax = bits;
}

void bl_combat_capture(int captured)
{
    captured = !!captured;
    if (combat_capture == captured) return;
    combat_capture = captured;
    if (!combat_capture) {
        memset(recovery, 0, sizeof recovery);
        bl_discipline_reset(&discipline_input);
        for (int i=0;i<2;i++) bl_combat_cancel(&combat[i]);
    }
}
void bl_combat_world(int world)
{
    world = !!world;
    if (combat_world == world) return;
    combat_world = world;
    if (!combat_world) {
        memset(recovery, 0, sizeof recovery);
        bl_discipline_reset(&discipline_input);
        for (int i=0;i<2;i++) bl_combat_cancel(&combat[i]);
    }
}
void bl_combat_reset(void)
{
    memset(recovery, 0, sizeof recovery);
    bl_discipline_reset(&discipline_input);
    for(int i=0;i<2;i++) bl_combat_cancel(&combat[i]);
}
int bl_combat_route(int button,int down)
{
    if ((unsigned)button >= 2) return 0;
    bl_recovery_edge(&recovery[button], down, recovery_eligible());
    int eligible= combat_eligible();
    int routed=bl_combat_edge(&combat[button],down,eligible);
    static unsigned fallback_logged;
    if (down && !routed && bl_input_trace() && fallback_logged++ < 64)
        fprintf(stderr,"[combat] normal mouse %d (ready=%d capture=%d world=%d dialog=%d)\n",
                button,combat_ready,combat_capture,combat_world,bl_dialog_active());
    return routed;
}

// Inside GameUI's hide (0x100059D0), for the "unpause" it sends.
static int in_hide, hide_arg, hide_console_open, hide_menu_open, hide_prior_pause;

static uint32_t guest_str(uint32_t *slot, const char *s)
{
    if (!*slot) {
        *slot = bl_guest_malloc((uint32_t)strlen(s) + 1);
        if (*slot) strcpy(bl_g2h(*slot), s);
    }
    return *slot;
}

static uint32_t ui_globals(_cpu *cpu)
{
    if (!ui) ui = bl_call_guest(cpu, bl_h2g(GameUI_Globals), BL_CDECL, 0, 0, NULL);
    return ui;
}

static uint32_t console_panel(void)
{
    uint32_t h = eng.console ? u32_at(eng.console) : 0;
    return h && u32_at(h + 4) ? u32_at(h + 8) : 0;
}

// vgui Panel::IsVisible (vtable +0x58).
static int visible(_cpu *cpu, uint32_t panel)
{
    uint32_t fn = bl_guest_vfunc(panel, 0x58);
    return fn && (uint8_t)bl_call_guest(cpu, fn, BL_THISCALL, panel, 0, NULL);
}

// IVEngineClient::GetLevelName (vtable +0x1A8), "" when there is no engine client.
static const char *level_name(_cpu *cpu)
{
    uint32_t ec = bl_guest_read32(ui_globals(cpu)), name = 0;
    uint32_t fn = bl_guest_vfunc(ec, 0x1a8);
    if (fn) name = bl_call_guest(cpu, fn, BL_THISCALL, ec, 0, NULL);
    return name ? (const char *)bl_g2h(name) : "";
}

static double engine_time(void) { return eng.time ? *(const double *)bl_g2h(eng.time) : 0; }

// The GameUI client pointer is already used by the console pause fix. Reapply
// defaults once after cfg/autoexec processing; do not overwrite Gothic changes
// when the options menu closes again. Direct commands are opt-in diagnostics.
static void combat_rebind(_cpu *cpu)
{
    const char *opt = getenv("BL_REPAIR_COMBAT");
    if (opt && !strcmp(opt,"0")) return;
    uint32_t globals = ui_globals(cpu), ec = globals ? u32_at(globals) : 0;
    if (!ec) return;
    // Only bootstrap once: later changes made in Gothic's options are authoritative.
    static int applied;
    if (applied) return;
    applied = 1;
    static uint32_t command[3];
    static const char *const binds[3] = {
        "bind MOUSE1 +attack", "bind MOUSE2 +attack2", "bind f +feed"
    };
    for (int i = 0; i < 3; i++) {
        uint32_t a = guest_str(&command[i], binds[i]);
        bl_call_guest(cpu,bl_h2g(engine_ClientCmdOrig),BL_THISCALL,ec,1,&a);
    }
    combat_ready = 1;
    fprintf(stderr,"[controls] engine bootstrap MOUSE1/+attack, MOUSE2/+attack2, F/+feed\n");
}
// Read-only interpreter probe, independent of the optional quest compass.
extern char vampire_python21_Py__IsInitialized[], vampire_python21_PyErr__Occurred[],
    vampire_python21_PyImport__GetModuleDict[], vampire_python21_PyModule__GetDict[],
    vampire_python21_PyDict__GetItemString[];
static uint32_t python_call(_cpu *cpu,const char *fn,int n,const uint32_t *args)
{
    return bl_call_guest(cpu,bl_h2g(fn),BL_CDECL,0,n,args);
}
static uint32_t python_lookup(_cpu *cpu,uint32_t dict,const char *key,uint32_t *slot)
{
    if(!dict)return 0;
    uint32_t name=guest_str(slot,key);
    if(!name)return 0;
    uint32_t args[2]={dict,name};
    return python_call(cpu,vampire_python21_PyDict__GetItemString,2,args);
}
static void python_probe(_cpu *cpu)
{
    static unsigned steady, attempted;
    if(attempted)return;
    static int enabled=-1;
    if(enabled<0){const char *opt=getenv("BL_PYTHON_PROBE");enabled=opt && !strcmp(opt,"1");}
    if(!enabled){attempted=1;return;}
    if(!combat_ready || !combat_capture || !combat_world ||
       bl_dialog_active() || bl_dialog_focus()>0){steady=0;return;}
    if(++steady<120)return;
    attempted=1;
    unsigned init=python_call(cpu,vampire_python21_Py__IsInitialized,0,NULL)!=0;
    fprintf(stderr,"[python] gameplay interpreter initialized=%u\n",init);
    if(!init)return;
    if(python_call(cpu,vampire_python21_PyErr__Occurred,0,NULL)){
        fprintf(stderr,"[python] pending game exception; probe left it untouched\n");return;
    }
    uint32_t mods=python_call(cpu,vampire_python21_PyImport__GetModuleDict,0,NULL);
    static uint32_t main_key,vampire_key,find_key,g_key,ccmd_key;
    uint32_t main=python_lookup(cpu,mods,"__main__",&main_key);
    uint32_t vampire=python_lookup(cpu,mods,"vampire",&vampire_key);
    uint32_t dict=main?python_call(cpu,vampire_python21_PyModule__GetDict,1,&main):0;
    unsigned find=python_lookup(cpu,dict,"FindPlayer",&find_key)!=0;
    unsigned glob=python_lookup(cpu,dict,"G",&g_key)!=0;
    unsigned ccmd=python_lookup(cpu,dict,"ccmd",&ccmd_key)!=0;
    fprintf(stderr,"[python] modules __main__=%u vampire=%u; globals FindPlayer=%u G=%u ccmd=%u\n",
            main!=0,vampire!=0,find,glob,ccmd);
}
static int quit_requested;
void bl_request_game_quit(void) { if (!quit_requested) quit_requested = 1; }

void bl_combat_flush(void)
{
    if (!bl_thread_cpu) return;
    _cpu *cpu = bl_thread_cpu;
    if (quit_requested == 1) {
        uint32_t globals = ui_globals(cpu), ec = globals ? u32_at(globals) : 0;
        if (ec) {
            static uint32_t quit_cmd;
            uint32_t arg = guest_str(&quit_cmd, "quit");
            quit_requested = 2;
            fprintf(stderr, "[macos] requesting orderly engine shutdown\n");
            bl_call_guest(cpu, bl_h2g(engine_ClientCmdOrig), BL_THISCALL, ec, 1, &arg);
        }
        return;
    }
    if (quit_requested) return;
    python_probe(cpu);
    int id = discipline_input.pending < 0 ? -1 :
        bl_discipline_take(&discipline_input, combat_ready && bl_combat_gameplay_active());
    if (id < 0 && !combat[0].count && !combat[1].count && !combat[0].sent && !combat[1].sent) return;
    int eligible = combat_eligible();
    if (id < 0 && !combat[0].count && !combat[1].count &&
        (!combat[0].sent || eligible) && (!combat[1].sent || eligible)) return;
    uint32_t globals = ui_globals(cpu), ec = globals ? u32_at(globals) : 0;
    if (!ec) { memset(combat,0,sizeof combat); combat_ready=0; return; }
    if (bl_discipline_valid(id)) {
        // Unlike the no-argument spelling, the pinned server handler requires
        // exactly one discipline argument to enter its activation branch.
        static uint32_t commands[BL_DISCIPLINE_COUNT];
        char cmd[32]; snprintf(cmd, sizeof cmd, "vdiscipline_int %d", id);
        uint32_t arg = guest_str(&commands[id], cmd);
        // Use the very same two-argument interface slot as the native
        // discipline-selection HUD, rather than forwarding through ClientCmd.
        uint32_t send = bl_guest_vfunc(ec, 27 * 4);
        if (arg && send) {
            static int reported;
            if (!reported || bl_input_trace()) fprintf(stderr,"[combat] native discipline %d\n",id);
            reported = 1;
            uint32_t args[] = {arg, 1};
            bl_call_guest(cpu,send,BL_THISCALL,ec,2,args);
        }
    }
    static uint32_t cache[2][2];
    static const char *const cmds[2][2] = {{"-attack 241", "+attack 241"},
                                         {"-attack2 242", "+attack2 242"}};
    for (int i=0;i<2;i++) {
        int down=bl_combat_take(&combat[i],eligible);
        if (down < 0) continue;
        uint32_t a=guest_str(&cache[i][down],cmds[i][down]);
        if (a) bl_call_guest(cpu,bl_h2g(engine_ClientCmdOrig),BL_THISCALL,ec,1,&a);
    }
}

// Con_ShowConsole (engine 0x2010DC10, cdecl, no arguments).
void bl_engine_ShowConsole(_cpu *cpu)
{
    eng.paused = pop(cpu), eng.pause_count = pop(cpu), eng.pause_on = pop(cpu);
    eng.time = pop(cpu), eng.console = pop(cpu), eng.gameui = pop(cpu);
    int was_in_show = in_show, was_open_before = open_before;
    uint32_t panel = console_panel();
    if (visible(cpu, panel))
        open_before = 1;
    else {
        open_before = 0;
        const char *name = level_name(cpu);
        tracking = 1;
        menu_open = visible(cpu, u32_at(ui_globals(cpu) + 8));
        panel_at_open = panel;
        time_at_open = engine_time();
        snprintf(level_at_open, sizeof level_at_open, "%s", name);
    }
    in_show = 1;
    bl_call_guest(cpu, bl_h2g(engine_ShowConsoleOrig), BL_CDECL, 0, 0, NULL);
    if ((panel = console_panel())) {
        static uint32_t minimize;
        uint32_t zero = 0, args[2] = { guest_str(&minimize, "Minimize"), 0 };
        bl_call_guest(cpu, bl_h2g(GameUI_Frame_SetMinimizeButtonVisible), BL_THISCALL, panel, 1, &zero);
        // The title menu (+0xCC): FindChildByName (+0x98), then SetVisible (+0xB8).
        uint32_t menu = u32_at(panel + 0xcc), item = 0;
        if (menu) item = bl_call_guest(cpu, u32_at(u32_at(menu) + 0x98), BL_THISCALL, menu, 2, args);
        if (item) bl_call_guest(cpu, u32_at(u32_at(item) + 0xb8), BL_THISCALL, item, 1, &zero);
    }
    in_show = was_in_show, open_before = was_open_before;
}

// IVEngineClient::ClientCmd (engine 0x2001A570, thiscall, the command).
void bl_engine_ClientCmd(_cpu *cpu)
{
    uint32_t self = ecx, cmd = *(const uint32_t *)REG2PTR(esp + 4);
    if (self) combat_ready = 1;
    const char *s = cmd ? (const char *)bl_g2h(cmd) : NULL;
    if (s && (!strncasecmp(s,"bind ",5) || !strncasecmp(s,"unbind",6)))
        fprintf(stderr,"[controls] engine binding command: %.256s\n",s);
    eax = 1;
    // Going back to the menu the console came from does not pause again.
    if (s && reopening && !strcmp(s, "setpause")) return;
    if (s && in_show && !strcmp(s, "setpause")) {
        if (open_before) return;
        if (u32_at(eng.pause_count))
            console_pause = 1, prior_pause = 0;
        else if (u32_at(eng.paused) || u32_at(eng.pause_on)) {
            // Already paused by something else: that pause stays its owner's.
            prior_pause = 1, console_pause = 0;
            return;
        } else
            console_pause = 1, prior_pause = 0;
    }
    if (s && in_hide && hide_arg && hide_console_open && !hide_menu_open && hide_prior_pause && !strcmp(s, "unpause"))
        return;
    eax = bl_call_guest(cpu, bl_h2g(engine_ClientCmdOrig), BL_THISCALL, self, 1, &cmd);
}

// vgui Frame::SetVisible (GameUI 0x10022070, thiscall, the state): the console closing.
void bl_GameUI_FrameVisible(_cpu *cpu)
{
    uint32_t self = ecx, arg = *(const uint32_t *)REG2PTR(esp + 4), console = console_panel();
    uint32_t ret = bl_call_guest(cpu, bl_h2g(GameUI_FrameVisibleOrig), BL_THISCALL, self, 1, &arg);
    if (!(uint8_t)arg && self == console && tracking) {
        const char *name = level_name(cpu);
        // The same console on the same level, with no load in between.
        int same = panel_at_open == console_panel() && !strcmp(name, level_at_open) && engine_time() >= time_at_open;
        int owned = console_pause && same, hiding = in_hide, menu = menu_open;
        console_pause = tracking = prior_pause = 0;
        panel_at_open = 0;
        uint32_t ec = u32_at(ui_globals(cpu));
        if (owned && (!hide_arg || !hiding) && ec) {
            if (u32_at(eng.pause_on) && u32_at(eng.pause_count))
                *(uint32_t *)bl_g2h(eng.pause_count) = u32_at(eng.pause_count) - 1;
            else {
                static uint32_t unpause;
                uint32_t a = guest_str(&unpause, "unpause");
                bl_call_guest(cpu, bl_h2g(engine_ClientCmdOrig), BL_THISCALL, ec, 1, &a);
            }
        }
        if (same && !hiding) {
            uint32_t g = u32_at(eng.gameui), zero = 0;
            if (menu && g) {
                // IGameUI::ActivateGameUI (+0xC): back to the menu.
                reopening = 1;
                bl_call_guest(cpu, u32_at(u32_at(g) + 0xc), BL_THISCALL, g, 0, NULL);
                reopening = 0;
            } else if (!menu)
                bl_call_guest(cpu, bl_h2g(engine_HideGameUI), BL_CDECL, 0, 1, &zero);
        }
    }
    eax = ret;
}

// GameUI's hide of the game menu (0x100059D0, thiscall, a flag), which sends "unpause".
void bl_GameUI_HideUI(_cpu *cpu)
{
    uint32_t self = ecx, arg = *(const uint32_t *)REG2PTR(esp + 4);
    int s_in = in_hide, s_arg = hide_arg, s_con = hide_console_open, s_menu = hide_menu_open, s_prior = hide_prior_pause;
    in_hide = 1;
    hide_arg = (uint8_t)arg;
    hide_console_open = visible(cpu, console_panel());
    hide_menu_open = visible(cpu, u32_at(ui_globals(cpu) + 8));
    hide_prior_pause = prior_pause;
    uint32_t ret = bl_call_guest(cpu, bl_h2g(GameUI_HideUIOrig), BL_THISCALL, self, 1, &arg);
    combat_rebind(cpu);
    eax = ret;
    in_hide = s_in, hide_arg = s_arg, hide_console_open = s_con, hide_menu_open = s_menu, hide_prior_pause = s_prior;
}
