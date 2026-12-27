#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Create a writable, local config based on the user's existing config. Append
// the touch overlay bindings once, then let the player change them normally.
static inline int bl_ios_defaults_install(const char *config,const char *marker)
{
    if(access(marker,F_OK)==0&&access(config,F_OK)==0)return 0;
    char tmp[4096];
    int n=snprintf(tmp,sizeof tmp,"%s.ipad-tmp-XXXXXX",config);
    if(n<0||(size_t)n>=sizeof tmp){errno=ENAMETOOLONG;return -1;}
    int fd=mkstemp(tmp);if(fd<0)return -1;
    FILE *out=fdopen(fd,"wb");
    if(!out){close(fd);unlink(tmp);return -1;}
    FILE *in=fopen(config,"rb");
    int failed=0;
    if(in){
        char b[8192];size_t got;
        while((got=fread(b,1,sizeof b,in)))if(fwrite(b,1,got,out)!=got){failed=1;break;}
        if(ferror(in))failed=1;
        fclose(in);
    }else if(errno!=ENOENT)failed=1;
    // Deliberately do not use unbindall, or alter unrelated bindings.
    static const char defaults[]=
        "\n// iPad touch controls (first launch)\n"
        "bind \"w\" \"+forward\"\n"
        "bind \"s\" \"+back\"\n"
        "bind \"a\" \"+moveleft\"\n"
        "bind \"d\" \"+moveright\"\n"
        "bind \"SPACE\" \"+jump\"\n"
        "bind \"CTRL\" \"+duck\"\n"
        "bind \"e\" \"+use\"\n"
        "bind \"f\" \"+feed\"\n"
        "bind \"r\" \"+reload\"\n"
        "bind \"MOUSE1\" \"+attack\"\n"
        "bind \"MOUSE2\" \"+attack2\"\n"
        "bind \"`\" \"toggleconsole\"\n";
    if(!failed&&fwrite(defaults,1,sizeof defaults-1,out)!=sizeof defaults-1)failed=1;
    if(fflush(out)||fsync(fd))failed=1;
    if(fclose(out))failed=1;
    if(failed||rename(tmp,config)){unlink(tmp);return -1;}
    // Marker is intentionally separate because the engine can rewrite config.cfg.
    int flag=open(marker,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(flag<0)return -1;
    static const char installed[]="1\n";
    int ok=write(flag,installed,sizeof installed-1)==sizeof installed-1;
    close(flag);return ok?1:-1;
}
