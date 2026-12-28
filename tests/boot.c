// Milestone 3 boot test: starts the game the way Vampire.exe does, by loading
// launcher.dll and calling LauncherMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow)
// (cdecl: Vampire.exe pops the four arguments itself). Everything after that is the
// game's own start-up, recompiled; the run ends at the first unimplemented import
// (a trap naming it) or when LauncherMain returns.
//
//   boot <game dir> [command line]
//
// The default command line is "-window", with "-game Unofficial_Patch" added when that
// folder exists (GOG's shortcut does the same). -dev is left out: it sends every
// developer message to the console, and the Unofficial Patch's model precache prints
// thousands of them, which GameUI's RichText appends one character at a time.
//
// Headless: window, Direct3D, input and sound imports are stubs or traps here.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl_game_root.h"
#include <sys/stat.h>

#include "bl_win32.h"

uint32_t bl_k32_GetModuleHandleA_c(uint32_t name);

int bl_boot_main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <game dir> [command line]\n", argv[0]);
        return 2;
    }
    fprintf(stderr,"[boot] executable: %s\n[boot] game folder: %s\n",argv[0],argv[1]);
    const char *cmdline = argc > 2 ? argv[2] : "-window";
#ifdef BL_IOS_APP
    int nosound = getenv("BL_IOS_NOSOUND") && !strcmp(getenv("BL_IOS_NOSOUND"), "1");
    if (argc <= 2 && nosound) cmdline = "-window -nosound";
#endif
    int up=bl_game_up_status(argv[1]);
    fprintf(stderr,"[boot] Unofficial Patch: %s (%s)\n",
            up>0?"detected":up<0?"incomplete folder":"not installed",argv[1]);
    if (argc <= 2 && up>0) {
        cmdline = "-game Unofficial_Patch -window";
#ifdef BL_IOS_APP
        if (nosound) cmdline = "-game Unofficial_Patch -window -nosound";
#endif
    }
#ifdef BL_IOS_APP
    char ios_cmdline[512];
    if (argc <= 2) {
        const char *heap = getenv("BL_IOS_HEAP_KIB");
        unsigned long kib = heap ? strtoul(heap, NULL, 10) : 393216;
        if (kib < 204800 || kib > 524288) kib = 393216;
        const char *console = getenv("BL_IOS_CONSOLE");
        snprintf(ios_cmdline, sizeof ios_cmdline, "%s -novid%s -heapsize %lu", cmdline,
                 !console || strcmp(console,"0") ? " -console" : "", kib);
        cmdline = ios_cmdline;
    }
#else
    setvbuf(stdout, NULL, _IONBF, 0);
#endif
    fprintf(stderr, "[boot] command line: %s\n", cmdline);
    fprintf(stderr, "[boot] bl_vm_init\n");
    bl_vm_init();
    fprintf(stderr, "[boot] bl_cpu_new\n");
    void *cpu = bl_cpu_new(1u << 20);
    fprintf(stderr, "[boot] bl_win32_init\n");
    bl_win32_init(argv[1], cmdline);
    fprintf(stderr, "[boot] bl_loader_init\n");
    bl_loader_init();
    fprintf(stderr, "[boot] loading launcher.dll\n");

    uint32_t launcher = bl_load_module("launcher.dll");
    if (!launcher) {
        fprintf(stderr, "boot: launcher.dll did not load\n");
        return 1;
    }
    uint32_t launcher_main = bl_module_export(launcher, "LauncherMain");
    if (!launcher_main) {
        fprintf(stderr, "boot: launcher.dll has no LauncherMain\n");
        return 1;
    }
    uint32_t args[4] = { bl_k32_GetModuleHandleA_c(0), 0, bl_guest_strdup(cmdline), 1 /* SW_SHOWNORMAL */ };
    fprintf(stderr, "[boot] calling LauncherMain at guest 0x%08x\n", launcher_main);
    uint32_t ret = bl_call_guest(cpu, launcher_main, BL_CDECL, 0, 4, args);
    printf("boot: LauncherMain returned %u\n", ret);
    return (int)ret;
}

#ifndef BL_IOS_APP
int main(int argc,char **argv) { return bl_boot_main(argc,argv); }
#endif
