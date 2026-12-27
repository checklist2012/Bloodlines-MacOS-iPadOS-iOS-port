// user32, advapi32 and ws2_32 imports of the tools DLLs (tier0's assert dialog,
// registry settings, remote-console sockets). Headless until the window layer
// exists: no windows, an empty registry, sockets that trap.
#include <stdio.h>
#include <string.h>

#include "bl_input.h"
#include "bl_win32.h"

#define U32(addr) (*(uint32_t *)bl_g2h(addr))

uint32_t bl_u32_EndDialog_c(uint32_t dlg, uint32_t result) { (void)dlg, (void)result; return 1; }
uint32_t bl_u32_EnumWindows_c(uint32_t fn, uint32_t param) { (void)fn, (void)param; return 1; }
uint32_t bl_u32_GetWindowThreadProcessId_c(uint32_t w, uint32_t pid)
{
    (void)w;
    if (pid) U32(pid) = 0;
    return 0;
}

uint32_t bl_u32_GetDlgItemInt_c(uint32_t dlg, uint32_t id, uint32_t ok, uint32_t is_signed)
{
    (void)dlg, (void)id, (void)is_signed;
    if (ok) U32(ok) = 0;
    return 0;
}

uint32_t bl_u32_SetDlgItemInt_c(uint32_t dlg, uint32_t id, uint32_t v, uint32_t s)
{
    (void)dlg, (void)id, (void)v, (void)s;
    return 1;
}

uint32_t bl_u32_SetDlgItemTextA_c(uint32_t dlg, uint32_t id, uint32_t text)
{
    (void)dlg, (void)id, (void)text;
    return 1;
}

// ws2_32 by ordinal: 111 WSAGetLastError, 112 WSASetLastError.
static uint32_t wsa_error;
uint32_t bl_ws2_ws2_32_ord111_c(void) { return wsa_error; }
uint32_t bl_ws2_ws2_32_ord112_c(uint32_t e) { wsa_error = e; return 0; }
