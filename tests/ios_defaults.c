#include "bl_ios_defaults.h"
#include <assert.h>
int main(void)
{
    char dir[]="/tmp/bl-defaults-XXXXXX";
    assert(mkdtemp(dir));
    char cfg[256],marker[256];
    snprintf(cfg,sizeof cfg,"%s/config.cfg",dir);
    snprintf(marker,sizeof marker,"%s/defaults",dir);
    FILE *f=fopen(cfg,"w");assert(f);fputs("bind \"p\" \"pause\"\n",f);fclose(f);
    assert(bl_ios_defaults_install(cfg,marker)==1);
    char data[4096]={0};f=fopen(cfg,"r");assert(f);fread(data,1,sizeof data-1,f);fclose(f);
    assert(strstr(data,"bind \"p\" \"pause\""));
    assert(strstr(data,"bind \"f\" \"+feed\""));
    assert(strstr(data,"bind \"MOUSE1\" \"+attack\""));
    assert(strstr(data,"toggleconsole"));
    f=fopen(cfg,"w");assert(f);fputs("my custom settings\n",f);fclose(f);
    assert(bl_ios_defaults_install(cfg,marker)==0);
    f=fopen(cfg,"r");assert(f);assert(fgets(data,sizeof data,f));fclose(f);
    assert(!strcmp(data,"my custom settings\n"));
    unlink(cfg);assert(bl_ios_defaults_install(cfg,marker)==1);
    unlink(cfg);unlink(marker);rmdir(dir);
    puts("iPad defaults: OK");
    return 0;
}
