#include "bl_combat_defaults.h"
#include "bl_combat_input.h"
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
    char cfg[256], autoexec[256], overlay[256], data[4096];
    snprintf(cfg, sizeof cfg, "%s/config.cfg", dir);
    snprintf(autoexec,sizeof autoexec,"%s/autoexec.cfg",dir);
    snprintf(overlay,sizeof overlay,"%s/bl-port-autoexec.cfg",dir);
    const char original[] = "bind \"F\" \"+feed\"\r\nbind \"MOUSE1\" \"\"\r\nbind \"MOUSE2\" \"+use\"\r\nsensitivity 2";
    assert(bl_combat_cfg(cfg,cfg) == -1); assert(access(cfg,F_OK) != 0);
    assert(bl_combat_cfg(NULL,cfg) == 1);
    load(cfg,data,sizeof data); assert(strstr(data,"exec config_default.cfg"));
    assert(strstr(data,"bind \"f\" \"+feed\""));
    assert(unlink(cfg)==0);
    save(cfg, original);
    assert(bl_combat_cfg(cfg,cfg) == 1);
    load(cfg,data,sizeof data); assert(!strncmp(data,original,strlen(original)));
    assert(!strcmp(data+strlen(original),bl_combat_suffix));
    assert(bl_combat_cfg(cfg,cfg) == 0);
    assert(chmod(cfg,0444)==0);
    assert(bl_combat_cfg(cfg,cfg)==1);
    struct stat mode; assert(stat(cfg,&mode)==0 && (mode.st_mode&S_IWUSR));
    load(cfg,data,sizeof data); assert(!strcmp(data+strlen(original),bl_combat_suffix));
    save(cfg,"bind \"MOUSE1\" \"custom\"\n"); // engine rewrites config after logout
    assert(bl_combat_cfg(cfg,cfg) == 1); load(cfg,data,sizeof data);
    assert(strstr(data,"bind \"MOUSE1\" \"+attack\"\n"));
    const char script[]="exec cfg/other.cfg\nunbind MOUSE1\nbind MOUSE2 +use\n";
    save(autoexec,script); assert(bl_combat_cfg(autoexec,overlay) == 1);
    load(autoexec,data,sizeof data); assert(!strcmp(data,script));
    load(overlay,data,sizeof data); assert(!strncmp(data,script,strlen(script)));
    assert(!strcmp(data+strlen(script),bl_combat_suffix));
    assert(unlink(cfg)==0 && unlink(autoexec)==0 && unlink(overlay)==0 && rmdir(dir)==0);
    struct bl_combat_button b={0};
    assert(!bl_combat_edge(&b,1,0)); // ordinary UI click is not swallowed
    assert(!bl_combat_edge(&b,0,0));
    assert(bl_combat_edge(&b,1,1)); assert(bl_combat_edge(&b,0,1)); // same-frame tap
    assert(bl_combat_take(&b,1)==1); assert(bl_combat_take(&b,1)==0);
    assert(bl_combat_take(&b,1)==-1);
    assert(bl_combat_edge(&b,1,1)); assert(bl_combat_take(&b,1)==1);
    assert(bl_combat_take(&b,1)==-1); // hold remains down
    bl_combat_cancel(&b); assert(bl_combat_take(&b,0)==0); // focus loss release
    assert(bl_combat_take(&b,0)==-1);
    assert(bl_combat_edge(&b,1,1)); bl_combat_cancel(&b); assert(bl_combat_take(&b,0)==-1); // no phantom press
    for(int i=0;i<2;i++) {
        bl_input_vk(1,1);bl_input_vk(2,1);
        assert(bl_u32_GetKeyState_c(1)==0xffff8000u && bl_u32_GetKeyState_c(2)==0xffff8000u);
        bl_input_vk(1,0);bl_input_vk(2,0);
        assert(bl_u32_GetKeyState_c(1)==0 && bl_u32_GetKeyState_c(2)==0);
    }
    puts("Combat config, original autoexec preservation, direct input queue, mouse VK: OK");
}
