#include "bl_combat_defaults.h"
#include "bl_input.h"
#include <assert.h>
#include <string.h>
uint32_t bl_u32_GetKeyState_c(uint32_t key);
static void save(const char *path, const char *text) {
    FILE *f = fopen(path, "wb"); assert(f); assert(fputs(text, f) >= 0); assert(fclose(f) == 0);
}
static void load(const char *path, char *out, size_t cap) {
    FILE *f = fopen(path, "rb"); assert(f); size_t n = fread(out, 1, cap - 1, f);
    assert(!ferror(f)); out[n] = 0; assert(fclose(f) == 0);
}
int main(void) {
    char dir[] = "/tmp/bl-combat-XXXXXX"; assert(mkdtemp(dir));
    char cfg[256], marker[256], data[4096];
    snprintf(cfg, sizeof cfg, "%s/config.cfg", dir);
    snprintf(marker, sizeof marker, "%s/combat-v1", dir);
    const char original[] = "bind \"F\" \"+feed\"\r\nbind \"MOUSE1\" \"\"\r\nbind \"MOUSE2\" \"+use\"\r\nsensitivity 2";
    assert(bl_repair_combat_bindings(cfg, marker) == -1); assert(access(marker, F_OK) != 0);
    save(cfg, original);
    assert(bl_repair_combat_bindings(cfg, marker) == 1);
    load(cfg, data, sizeof data);
    assert(!strncmp(data, original, strlen(original)));
    assert(strstr(data + strlen(original), "bind \"MOUSE1\" \"+attack\"\n"));
    assert(strstr(data + strlen(original), "bind \"MOUSE2\" \"+attack2\"\n"));
    save(cfg, "bind \"MOUSE1\" \"my_custom_bind\"\n");
    assert(bl_repair_combat_bindings(cfg, marker) == 0);
    load(cfg, data, sizeof data); assert(!strcmp(data, "bind \"MOUSE1\" \"my_custom_bind\"\n"));
    assert(unlink(cfg) == 0); save(cfg, original);
    assert(unlink(marker) == 0); assert(bl_repair_combat_bindings(cfg, marker) == 1);
    assert(unlink(cfg) == 0); assert(unlink(marker) == 0); assert(rmdir(dir) == 0);
    for (int i = 0; i < 2; i++) {
        bl_input_vk(1, 1); bl_input_vk(2, 1);
        assert(bl_u32_GetKeyState_c(1) == 0xffff8000u);
        assert(bl_u32_GetKeyState_c(2) == 0xffff8000u);
        bl_input_vk(1, 0); assert(bl_u32_GetKeyState_c(1) == 0);
        assert(bl_u32_GetKeyState_c(2) == 0xffff8000u);
        bl_input_vk(2, 0); assert(bl_u32_GetKeyState_c(2) == 0);
    }
    puts("Combat config migration and mouse VK state: OK");
}
